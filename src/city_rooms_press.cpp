// The Kingsmere Courier and Radio Kingsmere 97.1: tomorrow's pages, the file about herself, one line for the paper, a picture
// that comes up in the bath, telephones; and the second microphone (city_rooms_press_radio.inl). laras_home/city/places_press*.py
// make the rooms, city_press.h knows what is printed and what is on the air.
#include "city_rooms_play.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <functional>
#include <future>
#include <thread>

#include "almanac.h"
#include "city_fame.h"
#include "city_press.h"
#include "common.h"
#include "game_tr1.h"
#include "machine_paint.h"
#include "shortage.h"

namespace trmod { namespace city { namespace play {
namespace {
using paint::Canvas;
using Pixels = std::vector<uint32_t>;
constexpr uint32_t FWD = 1, BACK = 2, LEFT = 4, RIGHT = 8;
constexpr float kPi = 3.14159265f, kTurn = 6.2831853f;
bool ko() { return quest_in_korean(); }
const wchar_t* const kSides = L"\u2190 \u2192", *const kAct = L"E", *const kDown = L"{down}";     // for Play::hints: the strip draws the player's own keys
float ease(float x) { x = (std::min)(1.f, (std::max)(0.f, x)); return x * x * (3 - 2 * x); }
float mix(float a, float b, float t) { return a + (b - a) * t; }
float toward(float now, float want, float step) { return now < want ? (std::min)(want, now + step) : (std::max)(want, now - step); }
void world(const Mark& m, float x, float y, float z, float* out) {      // from the frame a mark stands in to the room's
    const float c = std::cos(m.yaw), s = std::sin(m.yaw);
    out[0] = m.p[0] + x * c + z * s; out[1] = m.p[1] + y; out[2] = m.p[2] + z * c - x * s;
}
bool away(const Play& p, const float* at, float reach) { return std::hypot(p.lara[0] - at[0], p.lara[2] - at[2]) > reach || std::fabs(p.lara[1] + 1 - at[1]) > 1.7f; }
void turned(roomgl::Extra& e, float yaw, float tilt, float roll) {      // rolled about z, then tilted about x, then turned about y, as RoomKit.at does
    const auto mul = [](const float* a, const float* b, float* o) {
        o[0] = a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1]; o[1] = a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0];
        o[2] = a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3]; o[3] = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
    };
    const float r[4] = {0, 0, std::sin(roll * .5f), std::cos(roll * .5f)}, t[4] = {std::sin(tilt * .5f), 0, 0, std::cos(tilt * .5f)}, y[4] = {0, std::sin(yaw * .5f), 0, std::cos(yaw * .5f)};
    float q[4];
    mul(t, r, q);
    mul(y, q, e.q);
}
void add(std::vector<roomgl::Extra>& out, const Play& p, const char* name, const float* at, float yaw = 0, float tilt = 0, float roll = 0, float scale = 1, uint32_t tint = 0xFFFFFFFF) {
    roomgl::Extra e;
    e.room = p.at; e.model = model(name); e.scale = scale; e.tint = tint;
    if (e.model < 0) return;
    memcpy(e.p, at, sizeof e.p);
    turned(e, yaw, tilt, roll);
    out.push_back(e);
}
// A picture w x h metres on a mark: upright with its middle there, or lying with its foot towards who faces the mark.
roomgl::Screen sheet_at(const Play& p, const Mark& m, int id, float w, float h, bool lying = false, float dx = 0, float dy = 0, float dz = 0) {
    roomgl::Screen s;
    s.room = p.at; s.picture = id; s.rough = .8f;
    float a[3], b[3];
    if (lying) { world(m, dx - w * .5f, dy, dz + h * .5f, s.o); world(m, dx + w * .5f, dy, dz + h * .5f, a); world(m, dx - w * .5f, dy, dz - h * .5f, b); }
    else { world(m, dx - w * .5f, dy - h * .5f, dz, s.o); world(m, dx + w * .5f, dy - h * .5f, dz, a); world(m, dx - w * .5f, dy + h * .5f, dz, b); }
    for (int i = 0; i < 3; ++i) { s.u[i] = a[i] - s.o[i]; s.v[i] = b[i] - s.o[i]; }
    return s;
}

// ------------------------------------------------------------------------------------------------ paper
const wchar_t* serif() { return ko() ? L"Malgun Gothic" : L"Georgia"; }
const wchar_t* type_() { return ko() ? L"Malgun Gothic" : L"Courier New"; }
const wchar_t* hand() { return ko() ? L"Malgun Gothic" : L"Segoe Print"; }
float px_of(float px) { return ko() ? px * .90f : px; }
// A page takes some 30 ms to set: that is done beside the game, by a painter that knows only values.
using Painter = std::function<Pixels()>;
std::atomic<int> painters{0};                       // who have been asked and are not done
template <class T> void beside(std::packaged_task<T()> work) {
    ++painters;
    // No thread to be had: the work is thrown away, and whoever waits for it is told so by get().
    if (!shortage::spare(shortage::Pages, [&] { std::thread([w = std::move(work)]() mutable { { auto now = std::move(w); now(); } --painters; }).detach(); })) --painters;
}
class Later {
    std::future<Pixels> way_;
    Pixels px_;
    bool there_ = false;
public:
    void ask(Painter f) {
        there_ = false;
        std::packaged_task<Pixels()> work(std::move(f));
        way_ = work.get_future();                   // of a task: letting go of it waits for nobody
        beside(std::move(work));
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
template <class F> Painter painted(int w, int h, F f) { return [w, h, f]() { Canvas c(w, h); f(c); return c.rgba(); }; }

// Sheets one takes up and turns: LEFT, RIGHT, E puts them down, so does walking off.
class Sheaf : public Thing {
    std::vector<Later> leaf_;
    float at_[3], eye_[3] = {}, t_ = 0;
    uint64_t opened_ = 0, given_ = 0;
    static uint64_t serial_;
protected:
    int now_ = 0, day_ = 0;
    float hour_ = 0;
    virtual int count() const = 0;
    virtual Painter painter(int page) const = 0;
    virtual void extent(int& w, int& h) const = 0;
    virtual void opened(Play&) {}
    virtual void closed(Play&) {}
    virtual const char* down() const { return "put_down"; }                // what E does
public:
    explicit Sheaf(const float* p) { memcpy(at_, p, 12); }
    void begin(Play& p) override {
        day_ = p.day; hour_ = p.hour;
        eye_[0] = p.lara[0]; eye_[1] = p.lara[1] + 1.58f; eye_[2] = p.lara[2];
        if (std::hypot(eye_[0] - at_[0], eye_[2] - at_[2]) < .35f) eye_[2] += .4f;            // nobody looks straight down his nose
        now_ = 0; t_ = 0; given_ = 0;
        opened_ = ++serial_;
        leaf_ = std::vector<Later>(size_t((std::max)(1, count())));
        p.sound("paper_big", at_, .8f);
        opened(p);
    }
    bool step(Play& p, bool pressed, uint32_t, uint32_t fresh, float dt) override {
        t_ += dt;
        if ((pressed && t_ > .4f) || (fresh & (FWD | BACK)) || away(p, at_, 2.f)) { p.sound("paper_big", at_, .5f); closed(p); return false; }
        const int to = now_ + (fresh & RIGHT ? 1 : 0) - (fresh & LEFT ? 1 : 0);
        if (to != now_ && to >= 0 && to < int(leaf_.size())) { now_ = to; p.sound("page_turn", at_, .9f); }
        for (int k : {now_, now_ + 1, now_ - 1}) if (k >= 0 && k < int(leaf_.size()) && !leaf_[size_t(k)].asked()) { leaf_[size_t(k)].ask(painter(k)); break; }          // one a step
        if (leaf_.size() > 1) p.hints.push_back({kSides, "turn_page"});
        p.hints.push_back({kAct, down()});
        return true;
    }
    bool page(std::vector<uint32_t>& px, int& w, int& h, uint64_t& of) override {
        const Pixels* q = now_ < int(leaf_.size()) ? leaf_[size_t(now_)].get() : nullptr;
        if (!q) return false;
        extent(w, h);
        if (q->size() < size_t(w) * h) return false;
        const uint64_t stamp = 0x5000000000ull | opened_ << 8 | uint64_t(now_);
        if (given_ != stamp || px.size() != size_t(w) * h) px = *q;
        of = given_ = stamp;
        return true;
    }
    bool view(float* from, float* look) override {
        for (int i = 0; i < 3; ++i) { from[i] = eye_[i]; look[i] = at_[i]; }
        look[1] -= .15f;
        return true;
    }
};
uint64_t Sheaf::serial_ = 0;
constexpr int kFirstDay = 87;                       // of the year, when the town's minutes began to run (year.cpp)
std::wstring date_words(int day) {
    const auto d = almanac::date(((day % 365) + 365) % 365);
    static const wchar_t* const m[12] = {L"January", L"February", L"March", L"April", L"May", L"June", L"July", L"August", L"September", L"October", L"November", L"December"};
    wchar_t s[48];
    if (ko()) swprintf_s(s, L"1997. %d. %d.", d.month, d.day); else swprintf_s(s, L"%d %ls 1997", d.day, m[d.month - 1]);
    return s;
}

// ================================================================================================ tomorrow, on the wall
// Three pages. The space of the main story is empty until five in the afternoon; and on the thirtieth of August nobody here knows
// what the morning will bring, so nothing is hung up for it but paper.
bool nobody_knows(int day) { return day == almanac::day_of(8, 30); }
Pixels to_come(int w, int h) {
    Canvas c(w, h);
    c.box(10, 8, float(w) - 20, float(h) - 58, 0xFFDFD8C6);
    for (int i = 0; i < 3; ++i) c.line(40.f + i * (w - 80) / 3.f, 120, 40.f + i * (w - 80) / 3.f, float(h) - 90, 0x50303840, 1.5f);
    c.turn(-5, w * .5f, h * .42f);
    c.text(ko() ? L"\uc544\uc9c1 \ube44\uc6c0" : L"to come", hand(), px_of(78), 0xE03A58B0, 60, h * .36f, float(w) - 120, Canvas::CENTRE);
    c.turn(0, 0, 0);
    return c.rgba();
}
class Pages final : public Sheaf {
    Mark wall_[3];
    Later small_[3];
    int hung_day_ = -9, hung_line_ = -9, hung_fame_ = -9;
    bool hung_lead_ = false, hung_ko_ = false;
    uint64_t stamp_ = 0;
    static constexpr int SW = 490, SH = 650;
    int count() const override { return 3; }
    void extent(int& w, int& h) const override { w = 980; h = 1300; }
    static Pixels full(int page, int day, bool lead) {
        if (nobody_knows(day)) return to_come(980, 1300);
        int w = 0, h = 0;
        Pixels px = press::sheet(page, (day + 1) % 365, lead, w, h);
        return w == 980 && h == 1300 && px.size() == size_t(w) * h ? px : to_come(980, 1300);
    }
    Painter painter(int page) const override {
        return [page, day = day_, lead = hour_ >= 17]() { return full(page, day, lead); };
    }
    void opened(Play& p) override { p.say(nobody_knows(p.day) ? "np_pages_hold" : p.hour < 17 ? "np_pages_early" : "np_pages"); }
public:
    using Sheaf::Sheaf;
    void idle(Play& p, float) override {
        if (!wall_[0].there) for (int i = 0; i < 3; ++i) wall_[i] = p.mark("np_page" + std::to_string(i));
        const bool lead = p.hour >= 17;
        if (hung_day_ == p.day && hung_lead_ == lead && hung_ko_ == ko() && hung_line_ == press::given() && hung_fame_ == fame::changes()) return;
        hung_day_ = p.day; hung_lead_ = lead; hung_ko_ = ko(); hung_line_ = press::given(); hung_fame_ = fame::changes();
        ++stamp_;
        for (int i = 0; i < 3; ++i) small_[i].ask([i, day = p.day, lead]() {
            const Pixels px = full(i, day, lead);
            Pixels out(size_t(SW) * SH);
            for (int y = 0; y < SH; ++y) for (int x = 0; x < SW; ++x) {
                uint32_t sum[3] = {};
                for (int j = 0; j < 2; ++j) for (int k = 0; k < 2; ++k) { const uint32_t v = px[size_t(y * 2 + j) * 980 + size_t(x * 2 + k)]; for (int q = 0; q < 3; ++q) sum[q] += v >> 24 > 200 ? v >> (8 * q) & 255 : 214 - 8u * q; }
                out[size_t(y) * SW + size_t(x)] = 0xFF000000u | sum[2] / 4 << 16 | sum[1] / 4 << 8 | sum[0] / 4;
            }
            return out;
        });
    }
    void show(Play& p, std::vector<roomgl::Extra>&, std::vector<roomgl::Screen>& s) override {
        for (int i = 0; i < 3; ++i) {
            const Pixels* const px = wall_[i].there ? small_[i].get() : nullptr;
            if (!px) continue;
            const int id = canvas("np_wall" + std::to_string(i), SW, SH, *px, stamp_ * 4 + uint64_t(i) + 1);
            if (id < 0) continue;
            auto q = sheet_at(p, wall_[i], id, .72f, .955f * .97f);
            q.s0 = .012f; q.s1 = .988f; q.t0 = .006f; q.t1 = .958f;
            s.push_back(q);
        }
    }
};

// ================================================================================================ the board, the wire, the clocks: they live by themselves
class Board final : public Thing {
    Mark board_, strip_;
    uint64_t seen_ = 0, wired_ = 0;
    Pixels chalk_, tape_;
    Later chalking_, typing_;
    uint64_t chalked_ = 0, taped_ = 0;
    float age_ = 99, look_ = 0, at_[3];
    bool on_ = false;
    static uint64_t sum(uint64_t k, const std::wstring& s) { for (wchar_t c : s) k = (k ^ uint64_t(c)) * 1099511628211ull; return k * 31 + 7; }
public:
    explicit Board(const float* p) { memcpy(at_, p, 12); }
    void begin(Play& p) override { on_ = true; look_ = 0; p.say("np_board"); }
    bool step(Play& p, bool pressed, uint32_t, uint32_t fresh, float dt) override {
        look_ += dt;
        if ((look_ > .5f && pressed) || (fresh & 15u) || away(p, at_, 2.4f)) on_ = false;
        refresh(p, dt);
        if (on_) p.hints.push_back({kAct, "np_key_leave"});
        return on_;
    }
    void idle(Play& p, float dt) override { on_ = false; refresh(p, dt); }
    void refresh(Play& p, float dt) {
        if (!board_.there) { board_ = p.mark("press_board"); strip_ = p.mark("press_ticker"); }
        if (const Pixels* q = chalked_ != seen_ ? chalking_.get() : nullptr) { chalk_ = *q; chalked_ = seen_; }
        if (const Pixels* q = taped_ != wired_ ? typing_.get() : nullptr) { tape_ = *q; taped_ = wired_; }
        if ((age_ += dt) < 2.f) return;
        age_ = 0;
        const bool k = ko();
        std::wstring line[6];
        uint64_t s = k ? 11 : 5;
        for (int i = 0; i < 6; ++i) { line[i] = nobody_knows(p.day) && i > 1 ? L"" : press::board(i, k); s = sum(s, line[i]); }
        if (s != seen_) {
            seen_ = s;
            chalking_.ask([k, line = std::vector<std::wstring>(line, line + 6)]() {
            Canvas c(720, 408, 0xFF2C3A34);
            c.speckle(9, .10f);
            const wchar_t* const face = k ? L"Malgun Gothic" : L"Segoe Print";
            c.text(k ? L"\ub0b4\uc77c" : L"TOMORROW", face, 34, 0xFFF2EFE2, 26, 12, 400, Canvas::LEFT, true);
            c.line(26, 62, 694, 64, 0xC0F2EFE2, 3);
            for (size_t i = 0; i < 6; ++i) {
                const float y = 74.f + float(i) * 54;
                float px = 28;
                if (line[i].empty()) { c.text(L"\u2014", face, 28, 0x80F2EFE2, 60, y + 2, 600); continue; }
                while (px > 15 && c.width(line[i], face, px) > 630) px -= 1;
                c.text(std::to_wstring(i + 1), face, 24, 0xFFE8C860, 26, y + 4, 40, Canvas::LEFT, true);
                c.text(line[i], face, px, i == 0 ? 0xFFFFFFFF : 0xFFE6E4D8, 64, y + (28 - px) * .5f, 650);
            }
            return c.rgba();
            });
        }
        std::wstring wire[3];
        s = k ? 13 : 3;
        for (int i = 0; i < 3; ++i) { wire[i] = press::wire(i, k); s = sum(s, wire[i]); }
        if (s != wired_) {
            if (wired_ && strip_.there) p.sound("np_ticker", strip_.p, .55f);
            wired_ = s;
            typing_.ask([k, wire = std::vector<std::wstring>(wire, wire + 3)]() {
            Canvas c(320, 240, 0xFFF0ECDC);
            float y = 226;
            for (size_t i = 0; i < 3 && y > 20; ++i) {           // the newest at the foot, just out of the machine
                const float h = c.text(wire[i], type_(), k ? 17.f : 18.f, 0x00000000, 16, 0, 288, Canvas::LEFT, false, false, true);
                y -= h + 14;
                c.text(wire[i], type_(), k ? 17.f : 18.f, 0xFF2A2830, 16, y, 288, Canvas::LEFT, false, false, true);
            }
            return c.rgba();
            });
        }
    }
    bool view(float* from, float* look) override {
        if (!on_ || !board_.there) return false;
        world(board_, .10f, .02f, 1.72f, from); world(board_, 0, 0, 0, look);
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>& s) override {
        if (board_.there && !chalk_.empty()) if (const int id = canvas("np_board", 720, 408, chalk_, chalked_ | 1); id >= 0) s.push_back(sheet_at(p, board_, id, 1.78f, 1.0f));
        if (strip_.there && !tape_.empty()) if (const int id = canvas("np_tape", 320, 240, tape_, taped_ | 1); id >= 0) {
            auto q = sheet_at(p, strip_, id, .23f, .17f);
            float a[3], b[3];
            world(strip_, -.115f, .00f, -.095f, q.o); world(strip_, .115f, .00f, -.095f, a); world(strip_, -.115f, .165f, -.150f, b);
            for (int i = 0; i < 3; ++i) { q.u[i] = a[i] - q.o[i]; q.v[i] = b[i] - q.o[i]; }
            s.push_back(q);
        }
        const float slow[4] = {0, 0, 0, -.183f};                // the harbour's own clock is eleven minutes behind, and has always been
        for (int i = 0; i < 4; ++i) {
            const Mark m = p.mark("np_clock" + std::to_string(i));
            if (!m.there) continue;
            const float h = p.hour + slow[i];
            add(e, p, "np_hand_h", m.p, m.yaw, 0, -kTurn * h / 12);
            float q[3];
            world(m, 0, 0, .003f, q);
            add(e, p, "np_hand_m", q, m.yaw, 0, -kTurn * (h - std::floor(h)));
        }
    }
};

// ================================================================================================ a word; the wire read aloud
class Told final : public Thing {
    std::vector<std::string> lines_;
    const char* sound_;
    float p_[3];
    size_t k_ = 0;
public:
    Told(std::vector<std::string> l, const char* sound, const float* p) : lines_(std::move(l)), sound_(sound) { memcpy(p_, p, 12); }
    void begin(Play& p) override { p.say(lines_[(k_++ + size_t(p.day)) % lines_.size()]); if (sound_) p.sound(sound_, p_, .7f); }
    bool step(Play&, bool, uint32_t, uint32_t, float) override { return false; }
};
class Wire final : public Thing {
    float p_[3];
    int k_ = 0;
public:
    explicit Wire(const float* p) { memcpy(p_, p, 12); }
    void begin(Play& p) override {
        std::wstring s;
        for (int i = 0; i < 6 && s.empty(); ++i) s = press::wire(k_++ % 6, ko());
        if (s.empty()) p.say("np_wire_none"); else p.say("np_wire", s);
        p.sound("np_ticker", p_, .8f);
    }
    bool step(Play&, bool, uint32_t, uint32_t, float) override { return false; }
};

// ================================================================================================ the telephones
struct Ring { int which = -1; float left = 0, next = 14, beat = 0; } ringing;      // one at a time
class Phone final : public Thing {
    int n_;
    float p_[3];
    int last_ = -1;
public:
    Phone(int n, const float* p) : n_(n) { memcpy(p_, p, 12); ringing = Ring(); }
    void begin(Play& p) override {
        const bool rang = ringing.which == n_;
        if (rang) ringing.which = -1;
        p.sound("np_lift", p_, .8f);
        if (!rang) { p.say(p.unit() < .5f ? "np_dial_1" : "np_dial_2"); return; }
        int k = int(p.unit() * 8.99f);
        if (k == last_) k = (k + 1) % 9;
        last_ = k;
        p.say("np_call_" + std::to_string(k + 1));
    }
    bool step(Play&, bool, uint32_t, uint32_t, float) override { return false; }
    void idle(Play& p, float dt) override {
        if (ringing.which == n_) {
            if ((ringing.beat -= dt) <= 0) { ringing.beat = 3.f; p.sound("np_ring", p_, 1); }
            if ((ringing.left -= dt) <= 0) { ringing.which = -1; ringing.next = 18 + 30 * p.unit(); }
        } else if (n_ == 0 && ringing.which < 0 && (ringing.next -= dt) <= 0) {
            ringing.which = p.unit() < .5f ? 0 : 1; ringing.left = 8.8f + 6 * p.unit(); ringing.beat = 0;
        }
    }
};

// ================================================================================================ the typewriter nobody dares to throw out
class Old final : public Thing {
    Mark page_;
    std::wstring want_;
    size_t typed_ = 0;
    float t_ = 0;
    int row_ = 0;
    std::vector<std::wstring> lines_;
    Pixels px_;
    uint64_t stamp_ = 0;
    void paint_() {
        Canvas c(300, 210, 0xFFEDE8D8);
        for (size_t i = 0; i < lines_.size(); ++i) {
            float x = 24;
            const float y = 24.f + 30 * float(i);
            for (size_t k = 0; k < lines_[i].size(); ++k) {     // every letter by itself: the e has jumped since 1944
                const std::wstring one(1, lines_[i][k]);
                const float w = ko() ? c.width(one, L"Malgun Gothic", 19) + 1 : 12.f;
                c.text(one, type_(), ko() ? 19.f : 21.f, one == L"e" ? 0xFF3A3638 : 0xFF2A2628, x, y - (one == L"e" ? 3.f : 0.f), 40);
                x += w;
            }
        }
        px_ = c.rgba();
        ++stamp_;
    }
public:
    void begin(Play& p) override {
        static const wchar_t* const en[4] = {L"now is the time for", L"the quick brown fox", L"l. croft was here", L"it still works"};
        static const wchar_t* const kr[4] = {L"\uc9c0\uae08\uc774\uc57c\ub9d0\ub85c", L"\ub2e4\ub78c\uc950 \ud5cc \uccc7\ubc14\ud034\uc5d0", L"\ub77c. \ud06c\ub85c\ud504\ud2b8 \ub2e4\ub140\uac10", L"\uc544\uc9c1 \ub41c\ub2e4"};
        page_ = p.mark("np_oldpage");
        if (lines_.size() >= 6) lines_.clear();
        want_ = (ko() ? kr : en)[row_++ % 4];
        lines_.push_back(L"");
        typed_ = 0; t_ = 0;
    }
    bool step(Play& p, bool, uint32_t, uint32_t fresh, float dt) override {
        if (fresh & 15u) { typed_ = want_.size(); return false; }
        p.hints.push_back({kDown, "np_key_leave"});
        t_ -= dt;
        if (t_ > 0) return true;
        if (typed_ >= want_.size()) { p.sound("np_bell", page_.p, .7f); p.say("np_old_" + std::to_string(1 + (row_ - 1) % 4)); return false; }
        lines_.back() += want_[typed_++];
        paint_();
        p.sound("np_key", page_.p, .9f);
        t_ = .10f + .09f * p.unit() + (want_[typed_ - 1] == L' ' ? .10f : 0.f);
        return true;
    }
    bool view(float* from, float* look) override {
        if (!page_.there) return false;
        world(page_, -.10f, .42f, .52f, from); world(page_, 0, -.02f, 0, look);
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>&, std::vector<roomgl::Screen>& s) override {
        if (px_.empty() || !page_.there) return;
        if (const int id = canvas("np_old", 300, 210, px_, stamp_); id >= 0) {
            auto q = sheet_at(p, page_, id, .20f, .14f);
            float a[3], b[3];
            world(page_, -.10f, .045f, -.006f, q.o); world(page_, .10f, .045f, -.006f, a); world(page_, -.10f, .180f, -.056f, b);
            for (int i = 0; i < 3; ++i) { q.u[i] = a[i] - q.o[i]; q.v[i] = b[i] - q.o[i]; }
            s.push_back(q);
        }
    }
};

// ================================================================================================ the file: CAB - CRU
// Cuttings of what she has really finished, and of the five small journeys before that. fame::print keeps to the player's own games.
struct Cutting { std::wstring head, text, note, when; };
std::vector<Cutting> cuttings() {
    const bool k = ko();
    std::vector<Cutting> out;
    static const wchar_t* const yr[3] = {L"1992", L"1994", L"1995"};
    for (int i = 0; i < 3; ++i) if (auto h = fame::print(fame::Before, fame::Cutting, i, k); !h.empty()) out.push_back({h, L"", L"", yr[i]});
    std::vector<int> order;
    for (int c = 0; c < fame::Before; ++c) if (fame::finished(fame::Chapter(c))) order.push_back(c);
    std::stable_sort(order.begin(), order.end(), [](int a, int b) { return fame::broke(a) < fame::broke(b); });
    for (int c : order) {
        Cutting q;
        q.head = fame::print(c, fame::Headline, 0, k);
        q.text = fame::print(c, fame::Standfirst, 0, k);
        q.note = fame::print(c, fame::Letter, 0, k);
        const double b = fame::broke(c);
        q.when = b < 0 ? (k ? L"\ub0a0\uc9dc \uc5c6\uc74c" : L"undated") : date_words(kFirstDay + int(b / 1440) + 1);
        if (!q.head.empty()) out.push_back(std::move(q));
    }
    return out;
}
class File final : public Sheaf {
    std::vector<Cutting> cut_;
    const char* down() const override { return "book_shut"; }
    int count() const override { return 1 + (int(cut_.size()) + 1) / 2 + 1; }
    void extent(int& w, int& h) const override { w = 1000; h = 1190; }
    static void clip(Canvas& c, const Cutting& q, float x, float y, float w, float h, float lean, unsigned seed) {
        c.turn(lean, x + w * .5f, y + h * .5f);
        c.box(x + 6, y + 8, w, h, 0x50000000);
        c.box(x, y, w, h, 0xFFE2DAC2);
        for (int i = 0; i < 14; ++i) { const unsigned r = (seed + unsigned(i)) * 2654435761u; c.shape({x + w * i / 14.f, y, x + w * (i + 1) / 14.f, y, x + w * (i + .5f) / 14.f, y + 2.f + r % 5}, 0xFFC9A46C); }      // cut with the bad scissors
        c.text(L"The Kingsmere Courier", L"Georgia", 17, 0xFF6A6258, x + 24, y + 18, w * .5f, Canvas::LEFT, false, true);
        c.text(q.when, type_(), ko() ? 16.f : 17.f, 0xFF35509A, x + w * .5f, y + 18, w * .5f - 24, Canvas::RIGHT);
        c.line(x + 24, y + 44, x + w - 24, y + 44, 0xFF6A6258, 1.5f);
        float yy = y + 54;
        yy += c.text(q.head, serif(), px_of(q.text.empty() ? 46.f : 40.f), 0xFF241F1B, x + 24, yy, w - 48, Canvas::LEFT, true, false, true) + 12;
        if (!q.text.empty()) yy += c.text(q.text, serif(), px_of(25), 0xFF2C2622, x + 24, yy, w - 48, Canvas::LEFT, false, false, true) + 12;
        for (float ln = yy + 6; ln < y + h - 26; ln += 13) for (int col = 0; col < 3; ++col) c.line(x + 24 + col * (w - 48) / 3, ln, x + 24 + (col + .92f) * (w - 48) / 3, ln, 0x50403830, 4);
        c.box(x + w * .5f - 60, y - 16, 120, 32, 0x90E8DFA8);
        c.turn(0, 0, 0);
        (void)seed;
    }
    Painter painter(int page) const override {
        return painted(1000, 1190, [page, all = cut_, pages = count(), day = day_](Canvas& c) {
            c.box(24, 26, 952, 1160, 0x70000000, 10);
            c.box(16, 14, 952, 1160, 0xFFC9A46C, 10);
            c.box(640, 0, 300, 40, 0xFFC9A46C, 8);
            c.speckle(77, .05f);
            c.text(L"CROFT, Miss L.", type_(), 21, 0xFF3A2C1C, 650, 9, 280, Canvas::CENTRE, true);
            const bool k = ko();
            if (page == 0) {                                    // the card in front
                c.turn(-1.2f, 490, 560);
                c.box(96, 196, 800, 640, 0x50000000); c.box(88, 186, 800, 640, 0xFFF2EBD6);
                c.line(88, 270, 888, 270, 0xFFC86058, 2);
                for (int i = 0; i < 9; ++i) c.line(88, 324.f + i * 54, 888, 324.f + i * 54, 0x7090A8C0, 1.5f);
                c.text(L"CROFT, Miss L.", type_(), 40, 0xFF2A2628, 120, 214, 600, Canvas::LEFT, true);
                const std::wstring n = std::to_wstring(all.size());
                const std::wstring rows[8] = {k ? L"\ucc98\uc74c \uc2e4\ub9b0 \ud574: 1992" : L"First cutting    : 1992", (k ? L"\uc624\ub824 \ub454 \uae30\uc0ac: " : L"Cuttings to date : ") + n,
                    k ? L"\uc8fc\uc18c: \ub9c8\uc744 \ubc16 \ud070 \uc9d1. \ubb38\uc740 \uc9d1\uc0ac\uac00 \uc5f0\ub2e4" : L"Address          : the big house. Butler answers",
                    k ? L"\uc9c1\uc5c5: \u2018\uc9c0\ub098\uac00\ub294 \uae38\u2019 (\ubcf8\uc778 \ub9d0)" : L"Occupation       : 'just passing' (her words)", k ? L"\uc0ac\uc9c4: \ud754\ub4e4\ub9b0 \uac83 9\uc7a5, \ub4b7\ubaa8\uc2b5 11\uc7a5" : L"Photographs      : 9 blurred, 11 of her back",
                    k ? L"\uac19\uc774 \ubcfc \uac83: \uc720\uc801, \uc9c0\ubd95, \ubcf4\ud5d8" : L"See also         : RUINS; ROOFS; INSURANCE", k ? L"\uc815\uc815 \uae30\uc0ac: \ub530\ub85c \ubcf4\uad00, \uc11c\ub78d \ub450 \uce78" : L"Corrections      : filed apart, two drawers", L""};
                for (int i = 0; i < 8; ++i) c.text(rows[i], type_(), k ? 26.f : 25.f, 0xFF2A2628, 120, 292.f + i * 54, 750);
                c.turn(3, 640, 780);
                c.text(k ? L"\uc774\ub984 \ucca0\uc790\ub294 \uaf2d \ud655\uc778\ud560 \uac83. H.M." : L"two f's? NO. one f, one t. H.M.", hand(), k ? 27.f : 29.f, 0xFF3A58B0, 430, 750, 480);
                c.turn(0, 0, 0);
            } else if (page == pages - 1) {                     // what is not there yet
                c.turn(1.4f, 490, 500);
                c.box(150, 250, 690, 440, 0xFFE9E2CC); c.frame(170, 270, 650, 400, 0xFF6A6258, 3);
                c.text(k ? L"\ube44\uc6cc \ub460" : L"SPACE HELD", serif(), px_of(64), 0xFF6A6258, 170, 390, 650, Canvas::CENTRE, true);
                c.text(date_words(day), type_(), 22, 0xFF35509A, 170, 490, 650, Canvas::CENTRE);
                c.text(k ? L"\ub2e4\uc74c \uc18c\uc2dd\uc740 \ubcf8\uc778\uc5d0\uac8c \ubb3c\uc5b4\ubcfc \uac83. \uc548 \ubb3b\ub294 \uac8c \ub098\uc744\uc9c0\ub3c4." : L"for whatever she is up to now. Don't guess. We guessed once.", hand(), px_of(26), 0xFF3A58B0, 190, 560, 610, Canvas::CENTRE, false, false, true);
                c.turn(0, 0, 0);
            } else {
                const size_t a = size_t(page - 1) * 2;
                clip(c, all[a], 70, 84, 800, 500, -1.3f, unsigned(page) * 7);
                if (a + 1 < all.size()) clip(c, all[a + 1], 112, 628, 790, 500, 1.1f, unsigned(page) * 7 + 3);
            }
        });
    }
public:
    using Sheaf::Sheaf;
    void begin(Play& p) override { cut_ = cuttings(); Sheaf::begin(p); p.say(cut_.size() > 3 ? "np_morgue" : "np_morgue_thin"); }
};

// ================================================================================================ one line for the paper
// A reporter's pad with six sentences: LEFT and RIGHT turn it, E hands it over. He rolls it into a tin, the tin goes up the pipe,
// and in the morning it is in the Courier, one letter wrong; the day after, the letter is put right.
class Editor final : public Thing {
    Mark desk_, tube_;
    enum { Asks, Sends, Done } at_ = Done;
    int pick_ = 0, shown_ = -1;
    bool shown_ko_ = false;
    float t_ = 0, turn_ = 0;
    Later leaf_;
    Pixels px_;
    uint64_t stamp_ = 0, given_ = 0;
    static constexpr int W = 1500, H = 900;
    void write() {
        shown_ = pick_; shown_ko_ = ko();
        leaf_.ask(painted(W, H, [n = pick_, text = press::saying(pick_, ko())](Canvas& c) {
            const float x = 780, y = 170, w = 620, h = 640;      // the pad, in the right half: he can still be seen
            c.turn(2.5f, x + w * .5f, y + h * .5f);
            c.box(x + 10, y + 14, w, h, 0x70000000, 6);
            c.box(x, y, w, h, 0xFFF6F0DA, 6);
            for (int i = 0; i < 10; ++i) c.line(x + 20, y + 120 + i * 50.f, x + w - 20, y + 120 + i * 50.f, 0x7090A8C0, 1.5f);
            for (int i = 0; i < 16; ++i) { c.ring(x + 30 + i * 37.5f, y - 4, 11, 0xFF8A9096, 4); c.disc(x + 30 + i * 37.5f, y + 12, 5, 5, 0xFF4A4438); }
            c.text(std::to_wstring(n + 1) + L" / 6", L"Georgia", 22, 0xFF8A7A60, x + w - 130, y + 34, 100, Canvas::RIGHT);
            c.text(text, hand(), ko() ? 38.f : 40.f, 0xFF2A3A7A, x + 40, y + 84, w - 80, Canvas::LEFT, false, false, true);
            c.turn(0, 0, 0);
        }));
    }
public:
    void begin(Play& p) override {
        desk_ = p.mark("press_desk"); tube_ = p.mark("np_tube");
        if (press::given() >= 0) { at_ = Done; p.say("np_ed_have"); return; }
        at_ = Asks; t_ = 0;
        pick_ = (p.day * 5) % 6;
        px_.clear(); given_ = 0;
        write();
        p.say(p.hour < 13 ? "np_ed_early" : p.hour >= 21 ? "np_ed_late" : "np_ed_ask");
    }
    bool step(Play& p, bool pressed, uint32_t, uint32_t fresh, float dt) override {
        t_ += dt;
        if (at_ == Done || !desk_.there || away(p, desk_.p, 2.8f)) return false;
        if (at_ == Asks) {
            if (fresh & (FWD | BACK)) { p.say("np_ed_no"); return false; }
            const int to = pick_ + (fresh & RIGHT ? 1 : 0) - (fresh & LEFT ? 1 : 0);
            if (to != pick_) { pick_ = (to + 6) % 6; p.sound("page_turn", desk_.p, .8f); }
            if (shown_ != pick_ || shown_ko_ != ko()) write();
            if (pressed && t_ > .5f) {
                if (!press::print_tomorrow(pick_)) { p.say("np_ed_have"); return false; }
                at_ = Sends; t_ = 0;
                p.say("np_ed_yes_" + std::to_string(1 + (p.day + pick_) % 3));
                p.sound("page_turn", desk_.p, .7f);
                return true;
            }
            p.hints.push_back({kSides, "np_key_other"}); p.hints.push_back({kAct, "np_key_give"}); p.hints.push_back({kDown, "np_key_none"});
            return true;
        }
        const auto at = [&](float s) { return t_ - dt < s && t_ >= s; };
        if (at(1.7f)) p.sound("np_flap", tube_.p, .9f);
        if (at(2.3f)) p.sound("np_whoosh", tube_.p, 1);
        if (at(4.6f)) p.say("np_ed_gone");
        return t_ < 4.8f;
    }
    bool page(std::vector<uint32_t>& px, int& w, int& h, uint64_t& of) override {
        if (at_ != Asks) return false;
        if (const Pixels* q = leaf_.get(); q && !q->empty() && q->size() == size_t(W) * H) { const uint64_t k = 0x7000000 + uint64_t(shown_) * 2 + uint64_t(shown_ko_); if (k != stamp_ || px_.empty()) { px_ = *q; stamp_ = k; } }
        if (px_.empty()) return false;
        w = W; h = H;
        if (given_ != stamp_ || px.size() != px_.size()) px = px_;
        of = given_ = stamp_;
        return true;
    }
    bool view(float* from, float* look) override {
        if (at_ == Done || !desk_.there) return false;
        float a[3], b[3];
        world(desk_, .30f, .78f, 1.45f, from); world(desk_, .55f, .36f, -.90f, look);        // over the desk at him; the pad covers the right half
        if (at_ == Sends && tube_.there) {
            const float k = ease((t_ - .9f) / .7f);
            world(tube_, .40f, .02f, .98f, a); world(tube_, .02f, .10f, 0, b);
            for (int i = 0; i < 3; ++i) { from[i] = mix(from[i], a[i], k); look[i] = mix(look[i], b[i], k); }
        }
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        if (at_ != Sends || !tube_.there || t_ < 1.f || t_ > 2.55f) return;
        const float in = ease((t_ - 1.f) / .7f), up = (std::max)(0.f, t_ - 2.25f);
        float c[3];
        world(tube_, .10f * (1 - in), -.16f - .10f * (1 - in) + .12f * in + 5 * up * up, .02f + .10f * (1 - in), c);
        add(e, p, "np_carrier", c, tube_.yaw, -kPi * .5f);
    }
};
}
} } }
#include "city_rooms_press_photo.inl"
#include "city_rooms_press_radio.inl"
namespace trmod { namespace city { namespace play { namespace {
std::unique_ptr<Thing> make_np(const std::string& what, const float* p) {
    const auto is = [&](const char* s) { return what == s; };
    if (is("np_pages")) return std::make_unique<Pages>(p);
    if (is("np_board")) return std::make_unique<Board>(p);
    if (is("np_ticker")) return std::make_unique<Wire>(p);
    if (is("np_phone0")) return std::make_unique<Phone>(0, p);
    if (is("np_phone1")) return std::make_unique<Phone>(1, p);
    if (is("np_old")) return std::make_unique<Old>();
    if (is("np_morgue")) return std::make_unique<File>(p);
    if (is("np_editor")) return std::make_unique<Editor>();
    if (is("np_bath")) return std::make_unique<Bath>();
    if (is("np_proofs")) return std::make_unique<Told>(std::vector<std::string>{"np_proof_1", "np_proof_2", "np_proof_3", "np_proof_4"}, "page_turn", p);
    if (is("h_np_hours")) return std::make_unique<Told>(std::vector<std::string>{"np_ads_1", "np_ads_2", "np_ads_3", "np_ads_4", "np_ads_5"}, nullptr, p);
    return nullptr;
}
const Registered kCourier("np_", make_np), kCourierHand("h_np_", make_np);
}
int press_painters() { return painters; }            // tests wait for them (rooms_press_test.cpp)
 } } }
