// A part of city_rooms_b.cpp: what one can hold up and read in Marlowe Books, the tides of the port, and the cat.
#include "book_words.inl"

bool ko() { return quest_in_korean(); }
std::wstring book(const char* key) {
    for (const auto& q : kBook) if (!strcmp(q.key, key)) return ko() ? q.ko : q.en;
    return L"";
}

// ------------------------------------------------------------------------------------------------ the tides of 1997
// Two waves, the moon's and the sun's, that fall together a day and a half after new and full moon. Hours since New Year,
// Greenwich; metres over the brass bolt in the harbour wall.
namespace tides {
struct Water { double at; float high; bool flood; };
float height(double t) { return float(2.42 + 1.36 * std::cos(6.283185307 / 12.4206012 * (t - 227.75)) + .47 * std::cos(6.283185307 / 12. * (t - 227.75))); }
// High and low waters of a day, at most five.
std::vector<Water> of_day(int day) {
    std::vector<Water> out;
    const double from = day * 24.;
    const float step = 1 / 20.f;
    for (int i = 0; i < 480; ++i) {
        const double t = from + i * step;
        const float a = height(t - step), b = height(t), c = height(t + step);
        if ((b >= a && b > c) || (b <= a && b < c)) out.push_back({t, b, b > c});
    }
    return out;
}
std::wstring clock(double hours) {
    const int m = int(std::floor(hours * 60 + .5)) % 1440;
    wchar_t s[16];
    swprintf_s(s, L"%d.%02d", (m + 1440) % 1440 / 60, m % 60);
    return s;
}
}

// ------------------------------------------------------------------------------------------------ pens
namespace pen {
using paint::Canvas;
constexpr uint32_t INK = 0xFF2A221C, SEPIA = 0xFF6A4A30, PALE = 0xFFB9A07A, PENCIL = 0xC0505660, BLUE = 0xFF2A3A7A, RED = 0xFF8C2420;
const wchar_t* serif() { return ko() ? L"Malgun Gothic" : L"Georgia"; }
const wchar_t* hand() { return ko() ? L"Malgun Gothic" : L"Segoe Print"; }
float size(float px) { return ko() ? px * .90f : px; }

struct Flow {                                       // text one under the other in a column
    Canvas& c;
    float x, y, w;
    void para(const std::wstring& s, float px, float after = .5f, uint32_t ink = INK, Canvas::Align a = Canvas::LEFT, bool bold = false, bool italic = false) {
        for (size_t from = 0; from <= s.size();) {  // line by line: GDI+ counts the break as a space and shifts what stands in the middle
            const size_t end = (std::min)(s.find(L'\n', from), s.size());
            y += end > from ? c.text(s.substr(from, end - from), serif(), size(px), ink, x, y, w, a, bold, italic && !ko(), true) : px;
            from = end + 1;
        }
        y += px * after;
    }
    void rule(uint32_t ink = INK, float thick = 1.5f, float part = 1) { c.line(x + w * (1 - part) * .5f, y, x + w * (1 + part) * .5f, y, ink, thick); y += 14; }
};

using Line = std::vector<float>;                    // x y x y ..
Line smooth_line(const Line& p, int n = 10) {       // through its points without a corner
    Line out;
    const int k = int(p.size() / 2);
    const auto at = [&](int i, int j) { i = (std::min)((std::max)(i, 0), k - 1); return p[size_t(i) * 2 + size_t(j)]; };
    for (int i = 0; i + 1 < k; ++i)
        for (int s = 0; s < n; ++s) {
            const float t = float(s) / float(n), t2 = t * t, t3 = t2 * t;
            for (int j = 0; j < 2; ++j)
                out.push_back(.5f * (2 * at(i, j) + (at(i + 1, j) - at(i - 1, j)) * t + (2 * at(i - 1, j) - 5 * at(i, j) + 4 * at(i + 1, j) - at(i + 2, j)) * t2 +
                                     (3 * at(i, j) - at(i - 1, j) - 3 * at(i + 1, j) + at(i + 2, j)) * t3));
        }
    out.push_back(at(k - 1, 0)); out.push_back(at(k - 1, 1));
    return out;
}
Line moved(Line p, float x, float y, float k = 1) { for (size_t i = 0; i < p.size(); ++i) p[i] = p[i] * k + (i % 2 ? y : x); return p; }
void rope(Canvas& c, const Line& way, float thick, uint32_t body, uint32_t edge) {        // laid rope, engraved
    const Line p = smooth_line(way, 14);
    c.lines(p, edge, thick + 5);
    c.lines(p, body, thick);
    float gone = 0;
    for (size_t i = 2; i + 1 < p.size(); i += 2) {
        const float dx = p[i] - p[i - 2], dy = p[i + 1] - p[i - 1], l = std::hypot(dx, dy);
        gone += l;
        if (gone < thick * .55f || l < .01f) continue;
        gone = 0;
        const float ux = dx / l, uy = dy / l, h = thick * .46f, s = thick * .34f;
        c.line(p[i] - uy * h - ux * s, p[i + 1] + ux * h - uy * s, p[i] + uy * h + ux * s, p[i + 1] - ux * h + uy * s, edge, 1.6f);
    }
}
void hatch(Canvas& c, float x, float y, float w, float h, float gap, uint32_t ink) { for (float q = gap; q < w; q += gap) c.line(x + q, y, x + q, y + h, ink, 1); }
}

// ------------------------------------------------------------------------------------------------ something with leaves
// A sheet as large as the picture is high. Left and right turn it, E or a step puts it back. The leaf is seen turning.
// A page takes 25 to 55 ms to set, so that is done beside the game: a painter knows only values, never the Thing itself.
using Pixels = std::vector<uint32_t>;
using Painter = std::function<Pixels()>;
class Later {                                       // pixels that somebody is still at
    std::future<Pixels> way_;
    Pixels px_;
    bool there_ = false;
public:
    void ask(Painter f) {
        there_ = false;
        shortage::spare(shortage::Pages, [&] {       // what the painter throws goes into the future: an empty page
            std::packaged_task<Pixels()> work(std::move(f));
            way_ = work.get_future();               // of a task: letting go of it waits for nobody
            std::thread(std::move(work)).detach();
        });
    }
    bool asked() const { return there_ || way_.valid(); }
    const Pixels* get() {
        if (!there_ && way_.valid() && way_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            if (!shortage::spare(shortage::Pages, [&] { px_ = way_.get(); })) px_.clear();
            there_ = true;
        }
        return there_ ? &px_ : nullptr;
    }
};
template <class F> Painter painted(int w, int h, F f) { return [w, h, f]() { paint::Canvas c(w, h); f(c); return c.rgba(); }; }

class Leaves : public Thing {
    std::map<int, Later> kept_;                     // this page and its neighbours
    int last_ = 0;
    float turn_ = 0;                                // 1 .. 0 while a leaf is on its way
    int way_ = 1, want_ = -1;                       // -1: no leaf is waiting for its page
    float t_ = 0;
    uint64_t given_ = 0;
    static uint64_t opened_;
protected:
    int now_ = 0;
    float at_[3], eye_[3] = {};
    int day_ = 0;
    virtual int count() const = 0;
    virtual Painter painter(int page) const = 0;
    virtual void extent(int& w, int& h) const { w = 1560; h = 1060; }
    virtual bool halves() const { return true; }    // two pages with a spine between them
    virtual const char* rustle() const { return "page_turn"; }
    virtual const char* down() const { return "book_shut"; }      // what E does, of rooms_words_keys.txt
    virtual void opened(Play&) {}
    void prepare() {
        for (auto i = kept_.begin(); i != kept_.end();) if (std::abs(i->first - now_) > 1 && i->first != last_) i = kept_.erase(i); else ++i;
        for (int k : {now_, now_ + 1, now_ - 1}) if (k >= 0 && k < count() && !kept_[k].asked()) { kept_[k].ask(painter(k)); return; }        // one a step
    }
    const Pixels* sheet(int page) { const auto i = kept_.find(page); return i == kept_.end() ? nullptr : i->second.get(); }
public:
    explicit Leaves(const float* p) { memcpy(at_, p, 12); }
    void begin(Play& p) override {
        day_ = p.day;
        eye_[0] = p.lara[0]; eye_[1] = p.lara[1] + 1.58f; eye_[2] = p.lara[2];
        if (std::hypot(eye_[0] - at_[0], eye_[2] - at_[2]) < .35f) eye_[2] += .45f;           // nobody looks straight down his nose
        kept_.clear();                              // the day or the tongue may be another one
        now_ = last_ = 0; turn_ = 0; t_ = 0; want_ = -1;
        ++opened_;
        prepare();
        p.sound(rustle(), at_, .8f);
        opened(p);
    }
    bool step(Play& p, bool pressed, uint32_t, uint32_t fresh, float dt) override {
        t_ += dt;
        if (count() > 1) p.hints.push_back({L"\u2190 \u2192", "turn_page"});
        p.hints.push_back({L"E", down()});
        if ((pressed && t_ > .4f) || (fresh & (FWD | BACK)) || far_from(p, at_, 2.f)) { p.sound(rustle(), at_, .5f); return false; }
        turn_ = toward(turn_, 0, dt * 2.6f);
        prepare();
        const int to = now_ + (fresh & RIGHT ? 1 : 0) - (fresh & LEFT ? 1 : 0);
        if (to != now_ && to >= 0 && to < count()) want_ = to;
        if (want_ >= 0 && turn_ < .35f && sheet(want_) && sheet(now_)) {
            last_ = now_; way_ = want_ > now_ ? 1 : -1; now_ = want_; turn_ = 1; want_ = -1;
            p.sound(rustle(), at_, .9f);
        }
        return true;
    }
    bool page(std::vector<uint32_t>& px, int& w, int& h, uint64_t& of) override {
        const Pixels* const ready = sheet(now_);
        if (!ready) return false;
        extent(w, h);
        const int phase = turn_ > 0 ? (std::max)(1, int(turn_ * 24)) : 0;
        of = opened_ << 24 | uint64_t(now_) << 12 | uint64_t(last_) << 6 | uint64_t(phase);
        if (of == given_ && px.size() == size_t(w) * h) return true;
        given_ = of;
        const Pixels& now = *ready;
        px = now;
        const Pixels* const old = phase ? sheet(last_) : nullptr;
        if (!old) return true;
        const Pixels& was = *old;
        const float u = smooth(1 - turn_);          // 0: still the old leaf, 1: the new one
        if (!halves()) {                            // a paper: the old page goes off sideways
            const int off = int(u * w) * way_;
            for (int y = 0; y < h - 48; ++y) for (int x = 0; x < w; ++x) {        // but not the line under it
                const int s = x + off;
                if (s >= 0 && s < w) { const uint32_t c = was[size_t(y) * w + s]; if (c >> 24 > 200) px[size_t(y) * w + x] = c; }
            }
            return true;
        }
        // The half that the leaf leaves behind shows the new spread, the half it goes to still the old one.
        const int mid = w / 2, leaf = 728;          // as Book::spread lays them
        const float k = std::cos(u * 3.14159f);     // 1: flat on the side it comes from, -1: on the other one
        for (int y = 26; y < (std::min)(h, 984); ++y) {
            const uint32_t* const o = was.data() + size_t(y) * w;
            const uint32_t* const n = now.data() + size_t(y) * w;
            uint32_t* const d = px.data() + size_t(y) * w;
            for (int x = 0; x < leaf; ++x) {        // x from the spine outwards
                const int to_side = way_ > 0 ? mid - 1 - x : mid + x, from_side = way_ > 0 ? mid + x : mid - 1 - x;
                d[to_side] = o[to_side];
                d[from_side] = n[from_side];
                const float reach = std::fabs(k);
                const int src = reach > .02f ? int(float(x) / reach) : leaf;
                if (src >= leaf) continue;
                const int side = k > 0 ? from_side : to_side;
                const uint32_t c = k > 0 ? o[way_ > 0 ? mid + src : mid - 1 - src] : n[way_ > 0 ? mid - 1 - src : mid + src];
                if (c >> 24 < 200) continue;
                const uint32_t dim = uint32_t(256 - 90 * (1 - reach));
                d[side] = (c & 0xFF000000u) | ((c & 0xFF00FFu) * dim >> 8 & 0xFF00FFu) | ((c & 0xFF00u) * dim >> 8 & 0xFF00u);
            }
        }
        return true;
    }
};
uint64_t Leaves::opened_ = 0;

// ------------------------------------------------------------------------------------------------ the books
class Book : public Leaves {
protected:
    static constexpr float L = 92, R = 818, W = 650, TOP = 78;              // the columns
    static void spread(paint::Canvas& c, int numbers, uint32_t cover_, uint32_t paper_) {
        c.box(14, 12, 1532, 990, 0xFF1A1410, 14);
        c.box(16, 14, 1528, 984, cover_, 12);
        for (int i = 0; i < 7; ++i) {               // the edges of the leaves under this one
            const uint32_t q = i % 2 ? 0xFFCDBF9C : 0xFFE2D6B4;
            c.box(34.f + i * 3, 26, 746.f - i * 3, 958, q);
            c.box(780, 26, 746.f - i * 3, 958, q);
        }
        c.box(54, 26, 1452, 958, paper_);
        for (int i = 0; i < 46; ++i) {              // the hollow at the spine
            const uint32_t a = uint32_t(74.f * std::exp(-float(i) / 13.f)) << 24;
            c.box(780.f - i - 1, 26, 1, 958, a | 0x3A2A18);
            c.box(780.f + i, 26, 1, 958, a | 0x3A2A18);
        }
        if (numbers > 0) {
            c.text(std::to_wstring(numbers), L"Georgia", 19, pen::SEPIA, L, 944, W, paint::Canvas::CENTRE);
            c.text(std::to_wstring(numbers + 1), L"Georgia", 19, pen::SEPIA, R, 944, W, paint::Canvas::CENTRE);
        }
        c.speckle(uint32_t(numbers * 31 + 7), .045f);
    }
public:
    using Leaves::Leaves;
    bool view(float* from, float* look) override {  // down at it, from where a reader stands
        for (int i = 0; i < 3; ++i) { from[i] = eye_[i]; look[i] = at_[i]; }
        look[1] -= .15f;
        return true;
    }
};

class TideBook final : public Book {
    int count() const override { return 1; }
    Painter painter(int) const override { return painted(1560, 1060, [day = day_](paint::Canvas& c) { draw(c, day); }); }
    static void draw(paint::Canvas& c, int day_) {
        spread(c, 0, 0xFF2C4A66, 0xFFEFE4C8);
        pen::Flow l{c, L, TOP + 6, W};
        l.para(book("tide.title"), 62, .05f, pen::INK, paint::Canvas::CENTRE, true);
        l.para(book("tide.for"), 34, .35f, pen::INK, paint::Canvas::CENTRE);
        l.rule(pen::INK, 2, .5f);
        l.para(book("tide.by"), 21, .9f, pen::SEPIA, paint::Canvas::CENTRE, false, true);
        for (const char* k : {"tide.1", "tide.2", "tide.3"}) l.para(book(k), 29, .55f);
        l.para(book("tide.4"), 29, .3f, pen::RED, paint::Canvas::LEFT, false, true);
        // the seven days
        const auto date = [](int day) { const auto d = almanac::date(day); wchar_t s[32];
            static const wchar_t* const en[7] = {L"Mon", L"Tue", L"Wed", L"Thu", L"Fri", L"Sat", L"Sun"};
            static const wchar_t* const k[7] = {L"\uc6d4", L"\ud654", L"\uc218", L"\ubaa9", L"\uae08", L"\ud1a0", L"\uc77c"};
            swprintf_s(s, L"%d.%d  %ls", d.day, d.month, ko() ? k[d.weekday] : en[d.weekday]); return std::wstring(s); };
        c.text(book("tide.week") + L"  " + date(day_), pen::serif(), pen::size(24), pen::INK, R, TOP, W, paint::Canvas::CENTRE, true);
        const float col[5] = {R + 6, R + 150, R + 292, R + 420, R + 560};
        float y = TOP + 50;
        c.line(R, y - 6, R + W, y - 6, pen::INK, 2);
        c.text(book("tide.high"), pen::serif(), pen::size(19), pen::SEPIA, col[1], y, 260, paint::Canvas::LEFT, false, true);
        c.text(book("tide.low"), pen::serif(), pen::size(19), pen::SEPIA, col[3], y, 260, paint::Canvas::LEFT, false, true);
        y += 34;
        float least = 9, least_y = 0;
        for (int i = 0; i < 7; ++i) {
            const auto w = tides::of_day((day_ + i) % 365);
            c.text(date(day_ + i), pen::serif(), pen::size(22), pen::INK, col[0], y + 12, 150, paint::Canvas::LEFT, i == 0);
            int hi = 0, lo = 0;
            for (const auto& q : w) {
                int& n = q.flood ? hi : lo;
                if (n > 1) continue;
                const float yy = y + n++ * 26;
                wchar_t s[16];
                swprintf_s(s, L"%.1f", q.high);
                c.text(tides::clock(q.at), L"Georgia", 22, pen::INK, col[q.flood ? 1 : 3], yy, 80, paint::Canvas::RIGHT);
                c.text(s, L"Georgia", 22, pen::SEPIA, col[q.flood ? 1 : 3] + 96, yy, 60);
                if (!q.flood && q.high < least) { least = q.high; least_y = yy; }
            }
            y += 60;
            c.line(R, y - 5, R + W, y - 5, 0x60604830, 1);
        }
        // the water of the first two days as a line
        const float top = y + 34, tall = 150;
        std::vector<float> xy;
        for (int i = 0; i <= 192; ++i) { xy.push_back(R + W * i / 192.f); xy.push_back(top + tall * (1 - tides::height(day_ * 24. + i * .25) / 4.6f)); }
        auto fill = xy;
        fill.push_back(R + W); fill.push_back(top + tall); fill.push_back(R); fill.push_back(top + tall);
        c.shape(fill, 0x503C6C8C);
        c.lines(xy, 0xFF2C4A66, 3);
        for (int i = 0; i <= 8; ++i) { const float x = R + W * i / 8.f; c.line(x, top + tall, x, top + tall + (i % 4 ? 8.f : 14.f), pen::INK, 1.5f); }
        c.line(R, top + tall, R + W, top + tall, pen::INK, 1.5f);
        // and what somebody thought of it
        c.oval(col[3] + 82, least_y + 14, 90, 15, pen::PENCIL, 2.5f);
        c.line(col[3] + 30, least_y + 34, col[3] - 60, y + 6, pen::PENCIL, 2.f);
        c.turn(-3, R + 150, y);
        c.text(book("tide.note"), pen::hand(), pen::size(21), pen::PENCIL, R + 30, y + 4, 600);
        c.turn(4, L + 300, 900);
        c.text(book("tide.note2"), pen::hand(), pen::size(20), pen::PENCIL, L + 210, 890, 420);
        c.turn(0, 0, 0);
    }
public:
    using Book::Book;
};

class Guide final : public Book {
    int count() const override { return 3; }
    static void sea_front(paint::Canvas& c, float x, float y, float w, float h) {              // an engraving in an oval
        using namespace pen;
        const float cx = x + w * .5f, cy = y + h * .5f;
        c.disc(cx, cy, w * .5f, h * .5f, 0xFFE4D3AC);
        const auto in = [&](float px, float py) { const float a = (px - cx) / (w * .5f), b = (py - cy) / (h * .5f); return a * a + b * b < .96f; };
        for (float yy = y; yy < y + h; yy += 5) {   // sky and water, line on line
            const bool sea = yy > cy + 20;
            float from = -1;
            for (float xx = x; xx <= x + w; xx += 6) {
                const float s = std::sin(xx * .031f + yy * .7f) + std::sin(xx * .013f - yy * .23f);
                const bool on = in(xx, yy) && (sea ? s > -.9f : s > .35f + (yy - y) / h);
                if (on && from < 0) from = xx;
                if (!on && from >= 0) { c.line(from, yy, xx, yy + (sea ? 1.5f : 0.f), sea ? 0xFF7A5A3C : 0xFFB59A70, sea ? 1.5f : 1.f); from = -1; }
            }
        }
        const float g = cy + 20;
        for (int i = 0; i < 15; ++i) {              // the town
            const float bx = cx - 250 + i * 33.f, bh = 26.f + float((i * 37) % 30);
            c.shape({bx, g, bx, g - bh, bx + 16, g - bh - 16, bx + 32, g - bh, bx + 32, g}, i % 2 ? 0xFF8A6A48 : 0xFF9C7C56);
            pen::hatch(c, bx, g - bh, 32, bh, 6, 0xFF5A3E28);
        }
        for (int s = -1; s <= 1; s += 2) {          // the Minster
            const float tx = cx - 60 + s * 24.f;
            c.shape({tx - 14, g, tx - 14, g - 120, tx, g - 172, tx + 14, g - 120, tx + 14, g}, 0xFF6A4A30);
            pen::hatch(c, tx - 14, g - 118, 28, 118, 5, 0xFF45301E);
        }
        c.box(cx + 60, g + 26, 190, 7, SEPIA);      // the pier
        for (int i = 0; i < 12; ++i) c.line(cx + 66 + i * 16.f, g + 30, cx + 62 + i * 16.f, g + 66, SEPIA, 2);
        c.disc(cx + 220, g + 14, 26, 20, 0xFF8A6A48);
        c.box(cx + 194, g + 12, 52, 16, 0xFFB59A70);
        c.shape({cx - 200, g + 62, cx - 70, g + 62, cx - 88, g + 84, cx - 184, g + 84}, INK);           // a steamer
        c.box(cx - 160, g + 46, 56, 16, 0xFFD8C49A);
        c.box(cx - 140, g + 18, 13, 30, INK);
        c.lines(smooth_line({cx - 133, g + 14, cx - 110, g - 4, cx - 76, g - 2, cx - 50, g - 16}), 0xB0604830, 7);
        for (int i = 0; i < 4; ++i) { const float q = cx - 20 + i * 44.f, r = cy - 70 - (i % 2) * 22.f; c.lines(smooth_line({q - 14, r - 5, q - 5, r - 8, q, r, q + 5, r - 8, q + 14, r - 5}), SEPIA, 2); }
        c.oval(cx, cy, w * .5f, h * .5f, INK, 3);
        c.oval(cx, cy, w * .5f + 7, h * .5f + 7, INK, 1);
    }
    static void plan(paint::Canvas& c, float x, float y) {      // 650 x 470
        using namespace pen;
        c.box(x, y, 650, 470, 0xFFE9DAB4);
        const Line shore = smooth_line({x, y + 372, x + 90, y + 352, x + 190, y + 380, x + 292, y + 356, x + 372, y + 362, x + 470, y + 392, x + 560, y + 366, x + 650, y + 384});
        Line sea = shore;
        for (float q : {x + 650, y + 470, x, y + 470}) sea.push_back(q);
        c.shape(sea, 0xFFC9CDB6);
        for (int k = 1; k < 6; ++k) c.lines(moved(shore, 0, k * 9.f), 0x70456070, 1);
        c.lines(shore, INK, 2.5f);
        const Line river = smooth_line({x + 352, y + 13, x + 330, y + 70, x + 372, y + 140, x + 340, y + 210, x + 318, y + 280, x + 330, y + 362});
        c.lines(river, INK, 25); c.lines(river, 0xFFC9CDB6, 20);
        unsigned d = 7;
        const auto roll = [&]() { d = d * 1664525u + 1013904223u; return float(d >> 8) / 16777216.f; };
        for (int i = 0; i < 12; ++i) for (int j = 0; j < 7; ++j) {           // the blocks, never quite square
            const float bx = x + 40 + i * 48.f + roll() * 8, by = y + 30 + j * 46.f + roll() * 8, bw = 26 + roll() * 14, bh = 22 + roll() * 12;
            if (std::fabs(bx + bw * .5f - (x + 345)) < 44 || roll() < .1f) continue;
            c.shape({bx, by + roll() * 5, bx + bw, by, bx + bw - roll() * 5, by + bh, bx + 3, by + bh - roll() * 3}, 0xFFB98A64);
            c.line(bx, by + bh, bx + bw, by + bh, 0xFF7A5030, 1.5f);
        }
        for (int i = 0; i < 40; ++i) {              // the old wall
            const float a = float(i) / 40 * kTurn, b = a + .09f;
            c.line(x + 236 + 150 * std::cos(a), y + 176 + 122 * std::sin(a), x + 236 + 150 * std::cos(b), y + 176 + 122 * std::sin(b), INK, 3);
        }
        c.box(x + 316, y + 176, 56, 13, 0xFFE9DAB4); c.frame(x + 316, y + 176, 56, 13, INK, 1.5f);
        c.lines({x, y + 60, x + 140, y + 74, x + 300, y + 40, x + 470, y + 58, x + 650, y + 30}, INK, 2);        // the railway
        for (int i = 0; i < 32; ++i) { const float q = x + 10 + i * 20.f; c.line(q, y + 44, q, y + 74, 0x50302018, 1); }
        c.line(x + 520, y + 376, x + 552, y + 446, INK, 6);
        const float spot[6][2] = {{206, 160}, {286, 336}, {470, 340}, {548, 440}, {466, 62}, {112, 300}};
        for (int i = 0; i < 6; ++i) {
            c.disc(x + spot[i][0], y + spot[i][1], 17, 17, 0xFFF4EAD0); c.ring(x + spot[i][0], y + spot[i][1], 17, RED, 2.5f);
            c.text(std::to_wstring(i + 1), L"Georgia", 22, RED, x + spot[i][0] - 20, y + spot[i][1] - 14, 40, Canvas::CENTRE, true);
        }
        c.frame(x, y, 650, 470, INK, 2.5f);
        c.lines({x + 596, y + 130, x + 596, y + 80}, INK, 2);
        c.shape({x + 596, y + 66, x + 588, y + 90, x + 604, y + 90}, INK);
        c.text(L"N", L"Georgia", 20, INK, x + 576, y + 132, 40, Canvas::CENTRE, true);
    }
    Painter painter(int page) const override { return painted(1560, 1060, [page](paint::Canvas& c) { draw(page, c); }); }
    static void draw(int page, paint::Canvas& c) {
        using paint::Canvas;
        spread(c, page * 2 + 1, 0xFF6A2620, 0xFFF0E2C0);
        pen::Flow l{c, L, TOP, W}, r{c, R, TOP, W};
        if (page == 0) {
            sea_front(c, L + 25, TOP + 40, 600, 420);
            l.y = TOP + 520;
            l.para(book("guide.title"), 44, .25f, pen::INK, Canvas::CENTRE, true);
            l.para(book("guide.for"), 24, .7f, pen::SEPIA, Canvas::CENTRE, false, true);
            l.rule(pen::INK, 1.5f, .3f);
            l.para(book("guide.by"), 19, 0, pen::INK, Canvas::CENTRE);
            r.y += 40;
            r.para(book("guide.2h"), 32, .5f, pen::INK, Canvas::CENTRE, true);
            r.rule(pen::SEPIA, 1.5f, .4f);
            r.y += 10;
            for (const char* k : {"guide.2a", "guide.2b", "guide.2c"}) r.para(book(k), 33, .7f);
            // a gentleman with a bicycle
            const float x = R + 250, y = r.y + 128;
            for (int i = 0; i < 2; ++i) { c.ring(x + i * 130.f, y + 60, 44, pen::INK, 3); for (int k = 0; k < 9; ++k) { const float a = k * kTurn / 9; c.line(x + i * 130.f, y + 60, x + i * 130.f + 43 * std::cos(a), y + 60 + 43 * std::sin(a), pen::SEPIA, 1); } }
            c.lines({x, y + 60, x + 34, y, x + 100, y, x + 60, y + 62, x, y + 60}, pen::INK, 4); c.line(x + 60, y + 62, x + 34, y, pen::INK, 4); c.lines({x + 130, y + 60, x + 100, y, x + 96, y - 14, x + 112, y - 20}, pen::INK, 4);
            c.lines(pen::smooth_line({x + 40, y - 12, x + 44, y - 58, x + 58, y - 78}), pen::INK, 17); c.lines({x + 54, y - 64, x + 84, y - 40, x + 108, y - 20}, pen::INK, 7);
            c.lines({x + 40, y - 6, x + 76, y + 20, x + 60, y + 66}, pen::INK, 9);
            c.disc(x + 64, y - 98, 14, 16, 0xFFD8B48C); c.box(x + 48, y - 117, 34, 7, pen::INK, 3); c.disc(x + 65, y - 116, 13, 10, pen::INK);
        } else if (page == 1) {
            l.para(book("guide.3h"), 30, .4f, pen::INK, Canvas::CENTRE, true);
            plan(c, L, l.y + 4);
            l.y += 492;
            l.para(book("guide.3k"), 27, 0);
            r.para(book("guide.4h"), 30, .4f, pen::INK, Canvas::CENTRE, true);
            const float cx = R + W * .5f, cy = r.y + 92;             // the clock, which is fast
            c.disc(cx, cy, 78, 78, 0xFF3A2A1E); c.disc(cx, cy, 70, 70, 0xFFF6ECD2);
            for (int i = 0; i < 12; ++i) { const float a = i * kTurn / 12; c.line(cx + 58 * std::sin(a), cy - 58 * std::cos(a), cx + 67 * std::sin(a), cy - 67 * std::cos(a), pen::INK, i % 3 ? 2.f : 4.f); }
            c.line(cx, cy, cx + 34 * std::sin(5.05f), cy - 34 * std::cos(5.05f), pen::INK, 6); c.line(cx, cy, cx + 52 * std::sin(.7f), cy - 52 * std::cos(.7f), pen::INK, 4);
            r.y += 196;
            for (const char* k : {"guide.4a", "guide.4b", "guide.4c"}) r.para(book(k), 30, .6f);
        } else {
            l.para(book("guide.5h"), 28, .5f, pen::INK, Canvas::CENTRE, true);
            const char* const ad[4] = {"guide.5a", "guide.5b", "guide.5c", "guide.5d"};
            for (int i = 0; i < 4; ++i) {
                const float y = l.y + i * 194.f;
                c.frame(L + 10, y, W - 20, 178, pen::INK, i % 2 ? 6.f : 2.5f, i == 2 ? 22.f : 0.f);
                if (i % 2 == 0) c.frame(L + 18, y + 8, W - 36, 162, pen::INK, 1, i == 2 ? 18.f : 0.f);
                std::wstring s = book(ad[i]);
                const size_t cut = s.find(L'\n');
                c.text(s.substr(0, cut), pen::serif(), pen::size(34), i == 2 ? pen::RED : pen::INK, L + 24, y + 18, W - 48, Canvas::CENTRE, true);
                pen::Flow{c, L + 24, y + 68, W - 48}.para(s.substr(cut + 1), 23, 0, pen::INK, Canvas::CENTRE, false, i % 2 == 1);
            }
            r.y += 20;
            r.para(book("guide.6h"), 30, .5f, pen::INK, Canvas::CENTRE, true);
            r.rule(pen::SEPIA, 1.5f, .4f);
            r.para(book("guide.6a"), 31, .5f);
            const float x = R + 330, y = (std::max)(r.y + 60, 690.f);         // the oyster
            c.disc(x, y + 8, 104, 58, 0xFF8A7860); for (int i = 0; i < 5; ++i) c.oval(x, y + 4, 98 - i * 9.f, 52 - i * 6.f, 0xFF6A5A48, 2);
            c.disc(x + 4, y, 60, 28, 0xFFE8E0D0); c.disc(x - 8, y + 2, 36, 16, 0xFFC8C4BC); c.disc(x + 28, y - 6, 7, 7, 0xFFFFFFFF);
            c.turn(-4, R + 100, 860);
            c.text(book("guide.6n"), pen::hand(), pen::size(27), pen::PENCIL, R + 40, 830, 500);
            c.turn(-2, R + 400, 890);
            c.text(book("guide.6m"), ko() ? L"Malgun Gothic" : L"Segoe Script", pen::size(26), pen::BLUE, R + 330, 868, 300);
            c.turn(0, 0, 0);
        }
    }
public:
    using Book::Book;
};

class Knots final : public Book {
    int count() const override { return 2; }
    Painter painter(int page) const override { return painted(1560, 1060, [page](paint::Canvas& c) { draw(page, c); }); }
    static void draw(int page, paint::Canvas& c) {
        using paint::Canvas;
        using namespace pen;
        spread(c, page * 2 + 1, 0xFF2E4438, 0xFFEEE6CE);
        Flow l{c, L, TOP, W}, r{c, R, TOP, W};
        constexpr uint32_t ROPE = 0xFFE6D2A2, EDGE = 0xFF4A3522, TWO = 0xFFC4A884;
        const auto letter = [&](const wchar_t* s, float x, float y) { c.disc(x, y, 17, 17, 0xFFEEE6CE); c.text(s, L"Georgia", 26, RED, x - 30, y - 17, 60, Canvas::CENTRE, true); };
        if (page == 0) {
            l.y += 60;
            l.para(book("knots.title"), 78, .15f, INK, Canvas::CENTRE, true);
            rope(c, {L + 110, l.y + 40, L + 240, l.y + 26, L + 330, l.y + 52, L + 420, l.y + 28, L + 545, l.y + 42}, 15, ROPE, EDGE);
            l.y += 100;
            l.para(book("knots.by"), 24, .3f, INK, Canvas::CENTRE);
            l.para(book("knots.ed"), 20, 1.4f, SEPIA, Canvas::CENTRE, false, true);
            l.para(book("knots.1a"), 34, .5f, INK, Canvas::CENTRE, false, true);
            l.para(book("knots.1b"), 29, 0, INK, Canvas::CENTRE);
            r.para(book("knots.2h"), 28, .4f, INK, Canvas::CENTRE, true);
            const float x = R + 120, y = r.y + 10;                             // the post lies across, the boat pulls downwards
            c.box(x - 60, y + 60, 540, 66, 0xFF8A6A48); c.frame(x - 60, y + 60, 540, 66, INK, 2.5f);
            for (int i = 0; i < 5; ++i) c.line(x - 50, y + 72 + i * 11.f, x + 470, y + 70 + i * 11.f + (i % 2) * 5.f, 0xFF6A4A30, 1.2f);
            rope(c, {x + 262, y + 142, x + 266, y + 200, x + 210, y + 232, x + 150, y + 250, x + 112, y + 276, x + 140, y + 300, x + 196, y + 296}, 20, ROPE, EDGE);     // the end, behind
            rope(c, {x + 196, y + 296, x + 262, y + 288, x + 300, y + 312, x + 270, y + 340, x + 200, y + 346}, 20, ROPE, EDGE);
            rope(c, {x + 186, y + 440, x + 184, y + 330, x + 186, y + 220, x + 182, y + 140, x + 172, y + 56}, 20, ROPE, EDGE);                                         // the standing part
            rope(c, {x + 200, y + 346, x + 130, y + 352, x + 112, y + 376, x + 150, y + 396, x + 206, y + 390}, 20, ROPE, EDGE);
            rope(c, {x + 214, y + 136, x + 206, y + 96, x + 214, y + 50}, 20, ROPE, EDGE);
            rope(c, {x + 262, y + 146, x + 252, y + 96, x + 256, y + 50}, 20, ROPE, EDGE);
            rope(c, {x + 236, y + 229, x + 186, y + 240, x + 140, y + 254}, 20, ROPE, EDGE);                                                                            // over the standing part
            rope(c, {x + 206, y + 390, x + 268, y + 384, x + 330, y + 402}, 20, ROPE, EDGE);
            r.y = y + 462;
            r.para(book("knots.2a"), 27, .5f);
            r.para(book("knots.2b"), 27, 0);
        } else {
            l.para(book("knots.3h"), 28, .4f, INK, Canvas::CENTRE, true);
            const float x = L + 75, y = l.y + 10;
            const Line a = {x - 30, y + 118, x + 90, y + 126, x + 180, y + 104, x + 300, y + 72, x + 366, y + 110, x + 372, y + 160, x + 366, y + 212, x + 300, y + 248, x + 180, y + 216, x + 90, y + 196, x - 30, y + 204};
            Line b;
            for (size_t i = 0; i < a.size(); i += 2) { b.push_back(2 * x + 500 - a[i]); b.push_back(a[i + 1]); }
            rope(c, b, 25, TWO, EDGE);
            rope(c, a, 25, ROPE, EDGE);
            const Line sb = smooth_line(b, 14);                                // where the dark rope comes over again
            const auto part = [&](float x0, float x1, bool upper) { Line q; for (size_t i = 0; i < sb.size(); i += 2) if (sb[i] > x0 && sb[i] < x1 && (sb[i + 1] < y + 160) == upper) { q.push_back(sb[i]); q.push_back(sb[i + 1]); } if (q.size() > 4) rope(c, q, 25, TWO, EDGE); };
            part(x + 212, x + 292, true);
            part(x + 212, x + 292, false);
            l.y = y + 306;
            l.para(book("knots.3a"), 31, .5f);
            l.para(book("knots.3b"), 31, 0);
            r.para(book("knots.4h"), 28, .05f, INK, Canvas::CENTRE, true);
            r.para(book("knots.4s"), 20, .2f, SEPIA, Canvas::CENTRE, false, true);
            const float X = R + 325, Y = r.y + 210;                            // his own
            Line t = {X - 330, Y + 40};
            for (int i = 0; i < 26; ++i) { const float q = float(i) * 1.13f, w = 60 + 96 * std::fabs(std::sin(q * .77f)); t.push_back(X + w * std::cos(q * 1.9f) * 1.25f); t.push_back(Y + w * std::sin(q * 1.37f + .6f)); }
            t.push_back(X + 320); t.push_back(Y - 60);
            rope(c, t, 19, ROPE, EDGE);
            const Line s = smooth_line(t, 14);
            for (size_t i = 60; i + 40 < s.size(); i += 92) rope(c, Line(s.begin() + ptrdiff_t(i / 2 * 2), s.begin() + ptrdiff_t(i / 2 * 2 + 22)), 19, ROPE, EDGE);
            letter(L"A", X - 286, Y - 10); letter(L"B", X + 6, Y - 186); letter(L"C", X + 196, Y + 120);
            r.y = Y + 226;
            r.para(book("knots.4a"), 32, .5f);
            r.para(book("knots.4b"), 32, 0);
        }
    }
public:
    using Book::Book;
};

class Novel final : public Book {
    int count() const override { return 2; }
    Painter painter(int page) const override { return painted(1560, 1060, [page](paint::Canvas& c) { draw(page, c); }); }
    static void draw(int page, paint::Canvas& c) {
        using paint::Canvas;
        using namespace pen;
        spread(c, page ? 3 : 0, 0xFF33473F, 0xFFF2E8D0);
        Flow l{c, L, TOP, W}, r{c, R, TOP, W};
        if (page == 0) {
            l.y += 130;
            l.para(book("novel.title"), 54, .5f, INK, Canvas::CENTRE, true);
            l.rule(INK, 1.5f, .25f);
            l.para(book("novel.by"), 32, 0, INK, Canvas::CENTRE);
            const float x = L + W * .5f, y = l.y + 130;                        // a bird cage under a cloth
            c.shape({x - 58, y + 70, x - 50, y - 30, x, y - 74, x + 50, y - 30, x + 58, y + 70}, 0xFF7A8A7E);
            for (int i = 0; i < 6; ++i) c.lines(smooth_line({x - 44 + i * 18.f, y + 70, x - 38 + i * 15.f, y - 20, x - 6 + i * 2.f, y - 72}), 0xFF4C5C50, 2);
            c.lines(smooth_line({x - 58, y + 70, x - 40, y + 80, x - 20, y + 68, x, y + 80, x + 20, y + 68, x + 40, y + 80, x + 58, y + 70}), 0xFF4C5C50, 3);
            c.ring(x, y - 86, 12, INK, 3);
            l.y = 830;
            l.para(book("novel.press"), 20, 0, INK, Canvas::CENTRE);
            c.turn(-5, L + 200, 110);
            c.text(book("novel.pen"), ko() ? L"Malgun Gothic" : L"Segoe Script", size(24), BLUE, L + 6, 92, 560);
            c.turn(-3, L + 500, 190);
            c.text(book("novel.pen2"), hand(), size(22), PENCIL, L + 470, 188, 200);
            c.turn(0, 0, 0);
            r.y += 70;
            r.para(book("novel.2h"), 28, 1.f, INK, Canvas::CENTRE);
            for (const char* k : {"novel.2a", "novel.2b", "novel.2c"}) r.para(book(k), 33, .42f);
        } else {
            l.y += 16;
            for (const char* k : {"novel.3a", "novel.3b", "novel.3c", "novel.3d", "novel.3e"}) l.para(book(k), 33, .42f);
            r.y += 16;
            for (const char* k : {"novel.4a", "novel.4b", "novel.4c"}) r.para(book(k), 33, .42f);
            float y = (std::max)(r.y + 24, 640.f);
            c.turn(-3, R + 100, y);
            c.text(book("novel.4n"), hand(), size(26), PENCIL, R + 30, y, 400);
            c.turn(2, R + 300, y + 60);
            c.text(book("novel.4m"), ko() ? L"Malgun Gothic" : L"Segoe Script", size(27), RED, R + 150, y + 54, 480);
            c.turn(-1, R + 100, y + 150);
            c.box(R + 60, y + 132, 520, 62, 0xFFF6E27A);
            c.text(book("novel.4o"), hand(), size(22), INK, R + 76, y + 144, 500);
            c.turn(0, 0, 0);
        }
    }
public:
    using Book::Book;
    bool view(float* from, float* look) override {              // from the armchair: the window, over the top of the page
        from[0] = at_[0] + .30f; from[1] = at_[1] + .14f; from[2] = at_[2] + .10f;
        look[0] = at_[0] - 1.6f; look[1] = at_[1] - .10f; look[2] = at_[2] + 1.0f;
        return true;
    }
    void opened(Play& p) override { p.sound("room_chair", at_, .7f); }
};

// ------------------------------------------------------------------------------------------------ the owner of the shop
class Cat final : public Thing {
    Mark spot_;
    float at_[3], t_ = 0, purr_ = 0, left_ = 0;
    size_t said_ = 0;
public:
    explicit Cat(const float* p) { memcpy(at_, p, 12); }
    void begin(Play& p) override {
        static const char* const kSay[] = {"cat_1", "cat_2", "cat_3"};
        p.say(kSay[said_++ % 3]);
        left_ = 9; t_ = 0;
    }
    void purr(Play& p, float dt, float want) {
        purr_ = toward(purr_, want, dt * .5f);
        if (purr_ <= 0) return;
        p.music = "cat_purr";
        p.music_gain = purr_;
        memcpy(p.music_p, spot_.there ? spot_.p : at_, 12);
    }
    bool step(Play& p, bool pressed, uint32_t, uint32_t fresh, float dt) override {
        t_ += dt; left_ -= dt;
        purr(p, dt, 1);
        return left_ > 0 && !(fresh & 15u) && !(pressed && t_ > .5f);
    }
    void idle(Play& p, float dt) override {
        if (!spot_.there) spot_ = p.mark("cat");
        t_ += dt;
        if (p.music.empty()) purr(p, dt, 0);
    }
    bool view(float* from, float* look) override {
        if (!spot_.there) return false;
        near_mark(spot_, -.08f, .40f, .50f, from);
        near_mark(spot_, .02f, .06f, 0, look);
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        const int k = model("cat_b");
        if (k < 0 || !spot_.there) return;
        roomgl::Extra q;
        q.room = p.at; q.model = k;
        memcpy(q.p, spot_.p, 12);
        const float b = spot_.yaw * .5f, u = std::fmod(t_, 3.4f) / 3.4f;            // in quickly, out slowly
        q.q[1] = std::sin(b); q.q[3] = std::cos(b);
        q.scale = 1 + .016f * (u < .38f ? smooth(u / .38f) : 1 - smooth((u - .38f) / .62f));
        e.push_back(q);
    }
};

static Registered r_tide("marlowe_tide", [](const std::string&, const float* p) -> std::unique_ptr<Thing> { return std::make_unique<TideBook>(p); });
static Registered r_guide("marlowe_guide", [](const std::string&, const float* p) -> std::unique_ptr<Thing> { return std::make_unique<Guide>(p); });
static Registered r_knots("marlowe_knots", [](const std::string&, const float* p) -> std::unique_ptr<Thing> { return std::make_unique<Knots>(p); });
static Registered r_novel("marlowe_novel", [](const std::string&, const float* p) -> std::unique_ptr<Thing> { return std::make_unique<Novel>(p); });
static Registered r_cat("marlowe_cat", [](const std::string&, const float* p) -> std::unique_ptr<Thing> { return std::make_unique<Cat>(p); });
