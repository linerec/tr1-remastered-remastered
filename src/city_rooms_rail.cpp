// What Lara can do in the post office: a card to Winston, a stamp of her own design, a parcel on the scale. What the
// station has behind its wings is in the two .inl beside this. laras_home/city/places_rail.py leaves the marks, things_rail.py the
// models, paint_rail.py the views. See city_rooms_play.h.
#include "city_rooms_rail.h"
#include "city_rooms_play.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <mutex>

#include "almanac.h"
#include "city_moves.h"
#include "city_rooms.h"
#include "common.h"
#include "game_tr1.h"
#include "machine_gl.h"
#include "machine_paint.h"
#include "speech.h"
#include "year.h"

namespace trmod { namespace city {
namespace rail {
namespace {
std::mutex gate;                                            // over what is posted and what the views look like
std::vector<Card> box;                                      // posted, nobody has fetched them yet
constexpr size_t kBox = 8;
struct View { int w = 0, h = 0; std::vector<uint32_t> px; } view[kPictures];       // r in the low byte
constexpr int kW = 600, kH = 420;

void read_views() {                                         // under gate
    if (view[0].w) return;
    const rooms::File* const f = roomgl::file();
    size_t n = 0;
    const uint8_t* const raw = f ? f->get<uint8_t>("RAWP", n) : nullptr;
    for (size_t at = 0; raw && at + 32 <= n;) {
        char name[17] = {};
        uint32_t q[4];
        memcpy(name, raw + at, 16);
        memcpy(q, raw + at + 16, 16);
        at += 32;
        if (q[2] > n - at || q[2] != q[0] * q[1] * 4) break;
        for (int i = 0; i < kPictures; ++i)
            if (!strcmp(name, ("pr_card" + std::to_string(i)).c_str())) {
                view[i].w = int(q[0]); view[i].h = int(q[1]);
                view[i].px.resize(size_t(q[0]) * q[1]);
                memcpy(view[i].px.data(), raw + at, q[2]);
            }
        at += q[2];
    }
}
const wchar_t* const kSays[kLines][2] = {
    {L"Weather: English. Town: standing. Home for supper, unless something turns up.", L"\ub0a0\uc528\ub294 \uc601\uad6d\uc2dd. \ub3c4\uc2dc\ub294 \uc544\uc9c1 \uc11c \uc788\uc5b4. \ubcc4\uc77c \uc5c6\uc73c\uba74 \uc800\ub141\uc740 \uc9d1\uc5d0\uc11c \uba39\uc744\uac8c."},
    {L"Everything here is older than it looks, except the milk.", L"\uc5ec\uae30 \uc788\ub294 \uac74 \uc804\ubd80 \ubcf4\uae30\ubcf4\ub2e4 \uc624\ub798\ub410\uc5b4. \uc6b0\uc720\ub9cc \ube7c\uace0."},
    {L"Please do not dust the crate in the hall. It is not a crate.", L"\ud604\uad00\uc5d0 \ub454 \uc0c1\uc790, \uba3c\uc9c0 \ud138\uc9c0 \ub9c8. \uc0c1\uc790\uac00 \uc544\ub2c8\uac70\ub4e0."},
    {L"I have found a museum I am not allowed to borrow from. Back soon.", L"\uc720\ubb3c\uc744 \uc548 \ube4c\ub824\uc8fc\ub294 \ubc15\ubb3c\uad00\uc744 \ucc3e\uc558\uc5b4. \uae08\ubc29 \uac08\uac8c."},
    {L"Met a gull with your manners and none of your patience.", L"\uc708\uc2a4\ud134\ub9cc\ud07c \uc608\uc758 \ubc14\ub978 \uac08\ub9e4\uae30\ub97c \ub9cc\ub0ac\uc5b4. \ucc38\uc744\uc131\uc740 \uc708\uc2a4\ud134\uc774 \ub0ab\ub354\ub77c."},
    {L"If a man in a hat calls, I am out. If he calls twice, so are you.", L"\ubaa8\uc790 \uc4f4 \ub0a8\uc790\uac00 \ucc3e\uc544\uc624\uba74 \ub09c \uc9d1\uc5d0 \uc5c6\uc5b4. \ub450 \ubc88 \ucc3e\uc544\uc624\uba74 \uc708\uc2a4\ud134\ub3c4 \uc5c6\ub294 \uac70\uc57c."}};
const wchar_t* const kThanks[kLines][2] = {
    {L"Supper was kept, miss. It is still being kept.", L"\uc800\ub141\uc740 \ub0a8\uaca8 \ub450\uc5c8\uc2b5\ub2c8\ub2e4, \uc544\uac00\uc528. \uc9c0\uae08\ub3c4 \ub0a8\uaca8 \ub450\uace0 \uc788\uc2b5\ub2c8\ub2e4."},
    {L"I have looked at the milk, miss. It looked back.", L"\uc6b0\uc720\ub97c \uc0b4\ud3b4\ubcf4\uc558\uc2b5\ub2c8\ub2e4, \uc544\uac00\uc528. \uc6b0\uc720\ub3c4 \uc800\ub97c \uc0b4\ud3b4\ubcf4\ub354\uad70\uc694."},
    {L"I had dusted it, miss. It hummed. I have stopped.", L"\uc774\ubbf8 \ud138\uc5c8\uc2b5\ub2c8\ub2e4, \uc544\uac00\uc528. \uc6c5\uc6c5\uac70\ub9ac\uae30\uc5d0 \uadf8\ub9cc\ub450\uc5c8\uc2b5\ub2c8\ub2e4."},
    {L"I shall air the spare cabinet, miss, in case.", L"\ud639\uc2dc \ubaa8\ub974\ub2c8 \ube48 \uc9c4\uc5f4\uc7a5\uc744 \ud658\uae30\ud574 \ub450\uaca0\uc2b5\ub2c8\ub2e4, \uc544\uac00\uc528."},
    {L"I have always admired gulls, miss. From indoors.", L"\uac08\ub9e4\uae30\ub294 \ub298 \uc874\uacbd\ud574 \uc654\uc2b5\ub2c8\ub2e4, \uc544\uac00\uc528. \uc2e4\ub0b4\uc5d0\uc11c\uc694."},
    {L"He called twice, miss. I was extremely out.", L"\ub450 \ubc88 \ucc3e\uc544\uc654\uc2b5\ub2c8\ub2e4, \uc544\uac00\uc528. \uc800\ub294 \uc544\uc8fc \ucca0\uc800\ud788 \uc5c6\uc5c8\uc2b5\ub2c8\ub2e4."}};

bool collected(int day, float hour) {                       // does the bag still take it on this day?
    if (year::holiday(day)) return false;
    const int w = almanac::date(day).weekday;               // 0 Monday
    return w < 5 ? hour < 17.25f : w == 5 && hour < 12.5f;
}
// The head of a herring gull; s: its height.
void gull(paint::Canvas& c, float x, float y, float s, uint32_t ink, uint32_t paper) {
    static const float p[] = {-.42f, .50f, -.40f, .22f, -.30f, -.05f, -.16f, -.26f, .04f, -.33f, .20f, -.26f, .28f, -.14f, .50f, -.09f, .62f, -.02f, .62f, .07f, .54f, .05f, .28f, .05f, .18f, .12f, .14f, .28f, .22f, .50f};
    std::vector<float> q;
    for (size_t i = 0; i < sizeof p / sizeof *p; i += 2) { q.push_back(x + p[i] * s); q.push_back(y + p[i + 1] * s); }
    c.shape(q, ink);
    c.disc(x + .05f * s, y - .14f * s, .05f * s, .05f * s, paper);
    c.disc(x + .055f * s, y - .14f * s, .02f * s, .02f * s, ink);
}
}
void stamp(paint::Canvas& c, float x, float y, float w, bool own, const uint8_t* dots) {        // with its teeth; w wide, 1.32 w high
    const float h = w * 1.32f, r = w * .026f;
    c.box(x, y, w, h, 0xFFFAF8F0);
    for (int i = 0; i <= 14; ++i) { c.disc(x + w * float(i) / 14, y, r, r, 0xFFE9E2CE); c.disc(x + w * float(i) / 14, y + h, r, r, 0xFFE9E2CE); }
    for (int i = 0; i <= 18; ++i) { c.disc(x, y + h * float(i) / 18, r, r, 0xFFE9E2CE); c.disc(x + w, y + h * float(i) / 18, r, r, 0xFFE9E2CE); }
    const uint32_t ink = own ? 0xFF1E5078 : 0xFF962828, paper = 0xFFFAF8F0;
    const float e = w * .09f;
    if (!own) {
        c.box(x + e, y + e, w - 2 * e, h - 2 * e, ink);
        gull(c, x + w * .44f, y + h * .44f, w * .60f, paper, ink);
        c.text(L"26", L"Georgia", w * .26f, paper, x, y + h * .66f, w, paint::Canvas::CENTRE, true);
        return;
    }
    const float d = (w - 2 * e) / float(kStampW);
    for (int j = 0; j < kStampH; ++j) for (int i = 0; i < kStampW; ++i)
        if (const int k = j * kStampW + i; dots[k >> 3] >> (k & 7) & 1) c.box(x + e + d * float(i), y + e + d * float(j), d + .3f, d + .3f, ink);
    c.text(L"26", L"Georgia", w * .13f, ink, x, y + h - e - w * .10f, w - e, paint::Canvas::RIGHT, true);
}
bool take(Card& c) {
    const std::lock_guard<std::mutex> hold(gate);
    if (box.empty()) return false;
    c = box.front();
    box.erase(box.begin());
    return true;
}
bool full() { const std::lock_guard<std::mutex> hold(gate); return box.size() >= kBox; }
void post(const Card& c) { const std::lock_guard<std::mutex> hold(gate); if (box.size() < kBox) box.push_back(c); }
int comes(const Card& c) {
    int day = c.day;
    for (int k = 0; k < 9 && !collected(day, k ? 0.f : c.hour); ++k) ++day;
    do ++day; while (almanac::date(day).weekday == 6 || year::holiday(day % almanac::kDays));
    return day;
}
const wchar_t* says(const Card& q, bool ko) { return kSays[q.line % kLines][ko]; }
const wchar_t* thanks(const Card& q, bool ko) { return kThanks[q.line % kLines][ko]; }
// The view as it is, r in the low byte; empty when the city's rooms are not there.
std::vector<uint32_t> front(int picture) {
    const std::lock_guard<std::mutex> hold(gate);
    read_views();
    const View& v = view[(std::max)(0, picture) % kPictures];
    return v.w == kW && v.h == kH ? v.px : std::vector<uint32_t>();
}
// Rows that break between words, in Korean as well. The height it took.
float written(paint::Canvas& c, const std::wstring& s, const wchar_t* font, float px, uint32_t ink, float x, float y, float w) {
    std::wstring row;
    const float y0 = y;
    for (size_t at = 0; at <= s.size();) {
        size_t end = s.find(L' ', at);
        if (end == std::wstring::npos) end = s.size();
        const std::wstring word = s.substr(at, end - at), more = row.empty() ? word : row + L" " + word;
        if (!row.empty() && c.width(more, font, px) > w) { c.text(row, font, px, ink, x, y, w + 40); y += px * 1.72f; row = word; } else row = more;
        at = end + 1;
    }
    c.text(row, font, px, ink, x, y, w + 40);
    return y + px * 1.72f - y0;
}
void back_side(paint::Canvas& c, const Card& q, bool ko, int stage);          // 0 no stamp yet, 1 stamped, 2 posted
void face(paint::Canvas& c, const Card& q, bool back, bool ko) {
    using paint::Canvas;
    if (!back) {
        const auto px = front(q.picture);
        if (px.empty()) {                                   // from memory
            static const wchar_t* const name[] = {L"the light", L"the Minster, waiting", L"in season"};
            c.box(0, 0, kW, kH, 0xFFFAF6E8);
            c.box(12, 12, kW - 24, kH - 60, q.picture == 0 ? 0xFF3A6EA0 : q.picture == 1 ? 0xFF6A4A78 : 0xFF7E9090);
            gull(c, 300, 200, 190, 0xFFFAF6E8, 0xFF3A6EA0);
            c.text(std::wstring(L"KINGSMERE   ") + name[q.picture % kPictures], L"Arial", 26, 0xFF28221E, 0, kH - 42, kW, Canvas::CENTRE, true);
            return;
        }
        // Rows of one colour as boxes: slow and sure, and done once a card.
        for (int y = 0; y < kH; ++y) for (int x = 0; x < kW;) {
            const uint32_t p = px[size_t(y) * kW + size_t(x)];
            int n = 1;
            while (x + n < kW && px[size_t(y) * kW + size_t(x + n)] == p) ++n;
            c.box(float(x), float(y), float(n), 1, 0xFF000000u | (p & 255) << 16 | (p & 0xFF00) | (p >> 16 & 255));
            x += n;
        }
        return;
    }
    back_side(c, q, ko, 2);
}
void back_side(paint::Canvas& c, const Card& q, bool ko, int stage) {
    using paint::Canvas;
    const uint32_t blue = 0xFF223A78, grey = 0xFF8A8070;
    c.box(0, 0, kW, kH, 0xFFF6F0DE);
    c.speckle(q.day * 7u + q.line, .05f);
    c.line(322, 40, 322, 330, 0xFFB8AC92, 1.5f);
    c.text(L"KINGSMERE VIEW CARD    Do not write below this line. Nobody ever has.", L"Georgia", 12, grey, 20, 390, 560, Canvas::CENTRE, false, true);
    const float tall = written(c, says(q, ko), ko ? L"Malgun Gothic" : L"Segoe Print", ko ? 25.f : 23.f, blue, 30, 58, 270);
    c.text(L"L.", L"Segoe Script", 40, blue, 200, (std::min)(300.f, 70 + tall), 100, Canvas::LEFT, false, false, false);
    const wchar_t* const to[] = {L"Winston", L"The Manor", L"by Kingsmere"};
    for (int i = 0; i < 3; ++i) {
        c.text(to[i], L"Segoe Print", 25, blue, 350, 206.f + 44 * i, 236);
        c.line(346, 244.f + 44 * i, 580, 244.f + 44 * i, 0xFFC8BCA0, 1.2f);
    }
    if (stage == 0) {
        c.frame(484, 22, 92, 121, 0xFFB8AC92, 1.5f);
        c.text(L"STAMP", L"Georgia", 13, 0xFFB8AC92, 484, 66, 92, Canvas::CENTRE);
        c.text(L"HERE", L"Georgia", 13, 0xFFB8AC92, 484, 84, 92, Canvas::CENTRE);
        return;
    }
    stamp(c, 484, 22, 92, q.own, q.stamp);
    if (stage == 1) return;                                 // the postmark comes at the sorting table
    const auto d = almanac::date(q.day);
    static const wchar_t* const month[] = {L"JAN", L"FEB", L"MAR", L"APR", L"MAY", L"JUN", L"JUL", L"AUG", L"SEP", L"OCT", L"NOV", L"DEC"};
    const uint32_t ink = 0xD0201C24;
    const float x = 446, y = 92;
    c.ring(x, y, 48, ink, 2.6f); c.ring(x, y, 33, ink, 1.4f);
    c.text(L"KINGSMERE", L"Arial", 11, ink, x - 50, y - 47, 100, Canvas::CENTRE, true);
    c.text(q.hour < 12 ? L"AM" : L"PM", L"Arial", 11, ink, x - 50, y + 34, 100, Canvas::CENTRE, true);
    c.text(std::to_wstring(d.day) + L" " + month[(d.month - 1) % 12], L"Arial", 17, ink, x - 50, y - 18, 100, Canvas::CENTRE, true);
    c.text(L"1997", L"Arial", 15, ink, x - 50, y + 2, 100, Canvas::CENTRE, true);
    for (int i = 0; i < 4; ++i) {                           // the killer bars run over the stamp
        std::vector<float> w;
        for (int k = 0; k <= 12; ++k) { w.push_back(x + 50 + 8.2f * k); w.push_back(y - 26 + 17.f * i + 4 * std::sin(k * 1.1f)); }
        c.lines(w, ink, 2.6f);
    }
}
}  // namespace rail

namespace play {
namespace {
constexpr uint32_t FWD = 1, BACK = 2, LEFT = 4, RIGHT = 8, WALK = 15, JUMP = 0x10;
constexpr float kPi = 3.14159265f;
float unit01(float x) { return (std::min)(1.f, (std::max)(0.f, x)); }
float ease(float x) { x = unit01(x); return x * x * (3 - 2 * x); }
float mix(float a, float b, float t) { return a + (b - a) * t; }
void at_mark(const Mark& m, float x, float y, float z, float* out) {       // x along what the mark stands before, y up, z out of it
    const float c = std::cos(m.yaw), s = std::sin(m.yaw);
    out[0] = m.p[0] + x * c + z * s; out[1] = m.p[1] + y; out[2] = m.p[2] - x * s + z * c;
}
// Tilted about its own x, rolled about its own z, then turned.
void put(std::vector<roomgl::Extra>& e, int room, const char* name, const float* p, float yaw = 0, float roll = 0, float tilt = 0, float scale = 1) {
    roomgl::Extra x;
    x.room = room; x.model = model(name); x.scale = scale;
    if (x.model < 0) return;
    memcpy(x.p, p, 12);
    const float sy = std::sin(yaw * .5f), cy = std::cos(yaw * .5f), sr = std::sin(roll * .5f), cr = std::cos(roll * .5f), st = std::sin(tilt * .5f), ct = std::cos(tilt * .5f);
    const float a[4] = {cr * st, sr * st, sr * ct, cr * ct};                 // roll after tilt
    x.q[0] = cy * a[0] + sy * a[2]; x.q[1] = cy * a[1] + sy * a[3]; x.q[2] = cy * a[2] - sy * a[0]; x.q[3] = cy * a[3] - sy * a[1];
    e.push_back(x);
}
bool ko() { return quest_in_korean(); }

// ------------------------------------------------------------------------------------------------ what she carries about in there
struct {
    bool card = false, own = false;                         // a card that wants posting; a stamp she has drawn
    rail::Card is;
    uint8_t stamp[70] = {};
    int last = 0;                                           // the view she took the last time
} hers;

// ------------------------------------------------------------------------------------------------ a card to Winston
class Write final : public Thing {
    Mark desk_;
    int stage_ = 9, picture_ = 0, line_ = 0;                // 0 the view, 1 the words, 2 it is stamped, 9 nothing
    float t_ = 0;
    bool thump_ = false;
    std::vector<uint32_t> px_;
    uint64_t of_ = 0, made_ = ~0ull;
    void draw() {                                           // the sheet, when something has changed
        const uint64_t want = uint64_t(stage_) * 4096 + uint64_t(picture_) * 512 + uint64_t(line_) * 16 + (thump_ ? 8 : 0) + (ko() ? 1 : 0) + 1;
        if (want == made_) return;
        made_ = want;
        ++of_;
        px_.clear();
        if (stage_ == 0) px_ = rail::front(picture_);
        if (!px_.empty()) return;
        rail::Card c;
        c.picture = uint8_t(picture_); c.line = uint8_t(line_);
        fill(c);
        paint::Canvas q(600, 420);
        if (stage_ > 0) rail::back_side(q, c, ko(), thump_ ? 1 : 0); else rail::face(q, c, false);
        px_ = q.rgba();
    }
    float hour_ = 12;
    int day_ = 0;
    void fill(rail::Card& c) const { c.day = int16_t(day_); c.hour = hour_; c.own = hers.own; memcpy(c.stamp, hers.stamp, sizeof c.stamp); }
public:
    void begin(Play& p) override {
        desk_ = p.mark("pr_card");
        t_ = 0; stage_ = 9; thump_ = false;
        day_ = p.day; hour_ = p.hour;
        if (hers.card) { p.say("pr_card_have"); return; }
        if (rail::full()) { p.say("pr_card_full"); return; }
        stage_ = 0; line_ = int(p.unit() * (rail::kLines - .01f)); picture_ = hers.last;
        p.say("pr_card_pick");
    }
    bool step(Play& p, bool pressed, uint32_t, uint32_t fresh, float dt) override {
        t_ += dt;
        if (stage_ == 9) return false;
        if (stage_ == 2) {
            if (!thump_ && t_ > .75f) {
                thump_ = true;
                p.sound("stamp", desk_.p, .9f);
                p.say("pr_card_done");
            }
            if (t_ < 2.6f || (t_ < 7 && !pressed && !(fresh & WALK))) return true;
            stage_ = 9;
            return false;
        }
        if ((fresh & (FWD | BACK)) && t_ > .3f) { stage_ = 9; return false; }     // she thinks better of it
        p.hints = {{L"{leftright}", stage_ ? "pr_key_words" : "pr_key_turn"}, {L"{use}", stage_ ? "pr_key_sign" : "pr_key_take"}};
        const int go = (fresh & RIGHT ? 1 : 0) - (fresh & LEFT ? 1 : 0);
        if (go && stage_ == 0) { picture_ = (picture_ + go + rail::kPictures) % rail::kPictures; p.sound("pr_card", desk_.p, .7f); }
        if (go && stage_ == 1) { line_ = (line_ + go + rail::kLines) % rail::kLines; p.sound("pen_scratch", desk_.p, .7f); }
        if (pressed && t_ > .35f) {
            t_ = 0;
            if (stage_ == 0) { stage_ = 1; p.sound("pen_scratch", desk_.p, .8f); p.say("pr_card_line"); return true; }
            stage_ = 2;
            hers.last = (picture_ + 1) % rail::kPictures;
            hers.is = rail::Card();
            hers.is.picture = uint8_t(picture_); hers.is.line = uint8_t(line_);
            hers.card = true;
        }
        return true;
    }
    bool view(float* from, float* look) override {
        if (!desk_.there || stage_ == 9) return false;
        at_mark(desk_, .02f, .52f, .38f, from); at_mark(desk_, 0, .02f, -.18f, look);          // over the desk, and before her own hands
        return true;
    }
    bool page(std::vector<uint32_t>& rgba, int& w, int& h, uint64_t& of) override {
        if (stage_ == 9) return false;
        draw();
        if (px_.size() != 600 * 420) return false;
        rgba = px_; w = 600; h = 420; of = of_;
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        if (stage_ == 9 || !desk_.there) return;
        float c[3];
        at_mark(desk_, 0, .001f, .02f, c);
        put(e, p.at, ("pr_view" + std::to_string(picture_)).c_str(), c, desk_.yaw + .06f);
    }
};

// ------------------------------------------------------------------------------------------------ the three slots
class Slot final : public Thing {
    Mark slot_;
    float t_ = 9;
    bool gone_ = true;
    void drop(Play& p) {
        if (gone_) return;
        gone_ = true;
        hers.is.day = int16_t(p.day); hers.is.hour = p.hour;
        hers.is.own = hers.own; memcpy(hers.is.stamp, hers.stamp, sizeof hers.stamp);
        rail::post(hers.is);
        hers.card = false;
        p.sound("pr_slot", slot_.p, 1);
        p.say("pr_gone_" + std::to_string(almanac::date(rail::comes(hers.is)).weekday));
    }
public:
    void begin(Play& p) override {
        slot_ = p.mark("pr_slot");
        t_ = 9; gone_ = true;
        if (!hers.card) { p.say("pr_slot_none"); return; }
        t_ = 0; gone_ = false;
    }
    bool step(Play& p, bool, uint32_t, uint32_t fresh, float dt) override {
        t_ += dt;
        if (t_ > 1.15f || ((fresh & WALK) && t_ > .3f)) drop(p);                   // once it is in her hand it goes in
        return t_ < 2.6f;
    }
    bool view(float* from, float* look) override {
        if (!slot_.there || t_ >= 2.6f) return false;
        at_mark(slot_, .07f, .15f, .42f, from); at_mark(slot_, .01f, -.01f, 0, look);
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        if (gone_ || !slot_.there) return;
        const float k = ease((t_ - .25f) / .85f);
        float c[3];
        at_mark(slot_, .05f * (1 - k), .003f + .02f * (1 - k), mix(.30f, -.10f, k), c);
        put(e, p.at, ("pr_view" + std::to_string(hers.is.picture)).c_str(), c, slot_.yaw + .10f * (1 - k), 0, .06f * (1 - k));
    }
};

// ------------------------------------------------------------------------------------------------ design a stamp
class Draw final : public Thing {
    static constexpr int kCell = 20, kX = 34, kY = 62, kPageW = 860, kPageH = 680;
    Mark desk_;
    uint8_t dot_[70] = {};
    int x_ = 10, y_ = 14, way_ = 0;                         // the pencil; the direction that is held
    float held_ = 0, t_ = 0, idle_ = 0;
    bool on_ = false, down_ = false, ink_ = true, moved_ = false;
    std::vector<uint32_t> base_, px_;
    uint64_t of_ = 1;
    int lang_ = -1;
    bool get(int x, int y) const { const int k = y * rail::kStampW + x; return dot_[k >> 3] >> (k & 7) & 1; }
    void set(int x, int y, bool v) {
        const int k = y * rail::kStampW + x;
        const uint8_t b = uint8_t(1 << (k & 7));
        dot_[k >> 3] = uint8_t(v ? dot_[k >> 3] | b : dot_[k >> 3] & ~b);
    }
    static void fill(std::vector<uint32_t>& o, int x, int y, int w, int h, uint32_t c) {
        for (int j = (std::max)(0, y); j < (std::min)(int(kPageH), y + h); ++j) for (int i = (std::max)(0, x); i < (std::min)(int(kPageW), x + w); ++i) o[size_t(j) * kPageW + size_t(i)] = c;
    }
    void ground() {                                         // everything that stands still
        if (lang_ == int(ko())) return;
        lang_ = int(ko());
        paint::Canvas c(kPageW, kPageH);
        using paint::Canvas;
        c.box(0, 0, kPageW, kPageH, 0xFFF3ECD8);
        c.speckle(26, .05f);
        c.frame(8, 8, kPageW - 16, kPageH - 16, 0xFF1A2A54, 3);
        c.text(L"DESIGN A STAMP", L"Georgia", 28, 0xFF1A2A54, 34, 18, 440, Canvas::LEFT, true);
        c.text(L"FORM P 26", L"Courier New", 18, 0xFF8A8070, 680, 24, 150, Canvas::RIGHT);
        c.text(L"The Postmaster's own", L"Georgia", 15, 0xFF6A6054, 480, 66, 170, Canvas::CENTRE, false, true);
        rail::stamp(c, 500, 90, 128, false, nullptr);
        c.text(L"Yours", L"Georgia", 15, 0xFF6A6054, 664, 66, 170, Canvas::CENTRE, false, true);
        c.text(lang_ ? L"\uc0c9\uc740 \ud558\ub098. \uc608\uc0b0\uc774 \uadf8\ub807\ub2e4." : L"One colour. It is the budget.", lang_ ? L"Malgun Gothic" : L"Georgia", 16, 0xFF8A8070, 480, 344, 360, Canvas::LEFT, false, !lang_);
        c.text(L"For the Postmaster", L"Georgia", 14, 0xFF8A8070, 480, 548, 200);
        c.line(480, 610, 830, 610, 0xFF8A8070, 1.2f);
        c.text(L"Entries become postage. The Postmaster's decision is a relief to everybody.", L"Georgia", 13, 0xFF8A8070, 480, 618, 350, Canvas::LEFT, false, true, true);
        base_ = c.rgba();
    }
    void draw() {
        ground();
        if (base_.size() != size_t(kPageW) * kPageH) return;
        px_ = base_;
        const uint32_t ink = 0xFF785020u, white = 0xFFF8FCFEu, line = 0xFFDCD2C4u, pale = 0xFFD2BCA0u;      // r in the low byte
        fill(px_, kX - 2, kY - 2, rail::kStampW * kCell + 5, rail::kStampH * kCell + 5, ink);
        for (int j = 0; j < rail::kStampH; ++j) for (int i = 0; i < rail::kStampW; ++i) {
            fill(px_, kX + i * kCell, kY + j * kCell, kCell + 1, kCell + 1, i % 10 == 0 || j % 7 == 0 ? pale : line);
            fill(px_, kX + i * kCell + 1, kY + j * kCell + 1, kCell - 1, kCell - 1, get(i, j) ? ink : white);
        }
        const int cx = kX + x_ * kCell, cy = kY + y_ * kCell;        // where the pencil is
        const uint32_t red = 0xFF2828D2u;
        fill(px_, cx - 1, cy - 1, kCell + 3, 3, red); fill(px_, cx - 1, cy + kCell - 1, kCell + 3, 3, red);
        fill(px_, cx - 1, cy - 1, 3, kCell + 3, red); fill(px_, cx + kCell - 1, cy - 1, 3, kCell + 3, red);
        fill(px_, 684, 90, 128, 169, white);                 // as it will look
        for (int j = 0; j < rail::kStampH; ++j) for (int i = 0; i < rail::kStampW; ++i) if (get(i, j)) fill(px_, 698 + i * 5, 104 + j * 5, 5, 5, ink);
        ++of_;
    }
    void finish(Play& p) {
        on_ = false;
        bool any = false;
        for (uint8_t b : dot_) any |= b != 0;
        memcpy(hers.stamp, dot_, sizeof dot_);
        hers.own = any;
        p.sound("stamp", desk_.p, .9f);
        p.say(any ? "pr_draw_done" : "pr_draw_none");
    }
public:
    void begin(Play& p) override {
        desk_ = p.mark("pr_draw");
        on_ = true; t_ = idle_ = held_ = 0; way_ = 0; down_ = false; moved_ = false;
        memcpy(dot_, hers.stamp, sizeof dot_);
        draw();
        p.say("pr_draw_how");
    }
    bool step(Play& p, bool pressed, uint32_t keys, uint32_t fresh, float dt) override {
        if (!on_) return false;
        p.hints = {{L"{around}", "pr_key_pencil"}, {L"{use}", "pr_key_ink"}, {L"{jump}", "pr_key_hand"}};
        t_ += dt;
        idle_ = keys & (WALK | JUMP | 0x2000040u) ? 0.f : idle_ + dt;
        if (((fresh & JUMP) && t_ > .4f) || idle_ > 90) { finish(p); return false; }
        const bool pen = (keys & 0x2000040u) != 0 || pressed;       // the action key, classic or modern
        bool change = false;
        if (pen && !down_ && t_ > .25f) { ink_ = !get(x_, y_); set(x_, y_, ink_); down_ = true; change = true; p.sound("pen_scratch", desk_.p, .5f); }
        if (!pen) down_ = false;
        const int way = int(keys & WALK);
        held_ = way == way_ ? held_ + dt : 0;
        const bool go = way && (way != way_ || held_ > .28f);
        way_ = way;
        if (go) {
            if (held_ > .28f) held_ -= .055f;               // eighteen dots a second
            const int x = (std::min)(rail::kStampW - 1, (std::max)(0, x_ + (way & RIGHT ? 1 : 0) - (way & LEFT ? 1 : 0)));
            const int y = (std::min)(rail::kStampH - 1, (std::max)(0, y_ + (way & BACK ? 1 : 0) - (way & FWD ? 1 : 0)));
            if (x != x_ || y != y_) { x_ = x; y_ = y; if (down_) set(x_, y_, ink_); change = true; }
        }
        if (change) draw();
        return true;
    }
    bool view(float* from, float* look) override {
        if (!on_ || !desk_.there) return false;
        at_mark(desk_, 0, .52f, .38f, from); at_mark(desk_, 0, .02f, -.16f, look);
        return true;
    }
    bool page(std::vector<uint32_t>& rgba, int& w, int& h, uint64_t& of) override {
        if (!on_ || px_.size() != size_t(kPageW) * kPageH) return false;
        rgba = px_; w = kPageW; h = kPageH; of = of_;
        return true;
    }
};

// ------------------------------------------------------------------------------------------------ the scale
class Weigh final : public Thing {
    struct Load { const char* model; float kg, high; const char* say; bool lives; };
    static const Load& load(int i) {
        static const Load all[4] = {{"pr_parcel4", 9.40f, .28f, "pr_weigh_1", false}, {"pr_parcel2", .85f, .12f, "pr_weigh_2", false}, {"pr_parcel0", 2.10f, .20f, "pr_weigh_3", true},
                                    {"pr_parcel1", 6.20f, .30f, "pr_weigh_4", false}};
        return all[i & 3];
    }
    Mark needle_, pan_;
    int which_ = -1;
    float t_ = 99, a_ = 0, v_ = 0;                          // the needle: kilogrammes shown, and how fast
    bool said_ = true;
    static std::wstring bill(float kg) {
        const int pence = kg <= 1 ? 270 : kg <= 2 ? 335 : kg <= 4 ? 455 : kg <= 6 ? 515 : kg <= 8 ? 590 : 670;
        wchar_t s[40];
        if (ko()) swprintf_s(s, L"%.1f\ud0ac\ub85c, %d\ud30c\uc6b4\ub4dc %02d", kg, pence / 100, pence % 100);
        else swprintf_s(s, L"%.2f kg, \u00a3%d.%02d", kg, pence / 100, pence % 100);
        return s;
    }
    float jump() const { return which_ >= 0 && load(which_).lives && t_ > 2.6f && t_ < 3.1f ? std::fabs(std::sin((t_ - 2.6f) * 2 * kPi)) : 0.f; }
    void find(Play& p) { if (!needle_.there) { needle_ = p.mark("pr_needle"); pan_ = p.mark("pr_pan"); } }
public:
    void begin(Play& p) override { find(p); which_ = (which_ + 1) & 3; t_ = 0; said_ = false; }
    bool step(Play& p, bool pressed, uint32_t, uint32_t fresh, float dt) override {
        const float was = t_;
        t_ += dt;
        if (was < .30f && t_ >= .30f) p.sound("pr_scale", pan_.p, 1);
        const float when = load(which_).lives ? 3.4f : 2.1f;
        if (!said_ && t_ >= when) { said_ = true; p.say(load(which_).say, bill(load(which_).kg)); }
        return !(said_ && (t_ > 7.5f || pressed || (fresh & WALK)));
    }
    void idle(Play& p, float dt) override { find(p); (void)dt; if (said_ && which_ >= 0 && t_ < 50) { t_ = 99; p.sound("pr_slot", pan_.p, .5f); } }       // it goes on its way
    bool view(float* from, float* look) override {
        if (!needle_.there || t_ > 50) return false;
        const float k = ease((t_ - .5f) / 1.4f);
        at_mark(needle_, mix(.18f, .12f, k), mix(.14f, .05f, k), mix(.62f, .72f, k), from);       // over the counter: she stands before it
        at_mark(needle_, 0, mix(-.34f, -.12f, k), mix(-.02f, .02f, k), look);
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        find(p);
        if (!needle_.there) return;
        const bool on = which_ >= 0 && t_ > .30f && t_ < 50;
        const float want = on ? load(which_).kg + 1.4f * jump() : 0.f, dt = 1 / 30.f;
        for (int i = 0; i < 4; ++i) { v_ += ((want - a_) * 90 - v_ * 5.5f) * dt * .25f; a_ += v_ * dt * .25f; }        // a spring, and oil
        const float turn = (-150 + 300 * (std::max)(-.3f, (std::min)(25.3f, a_)) / 25) * kPi / 180;
        put(e, p.at, "pr_needle", needle_.p, needle_.yaw, -turn);
        if (which_ >= 0 && t_ < 50) {
            const float fall = 1 - unit01(t_ / .30f);
            float c[3];
            at_mark(pan_, .01f * std::sin(t_ * 40) * jump(), .001f + .30f * fall * fall + .025f * jump(), .02f, c);
            put(e, p.at, load(which_).model, c, pan_.yaw + .22f, .05f * jump());
        }
    }
};

// ------------------------------------------------------------------------------------------------ position number three, please
class Call final : public Thing {
    Mark sign_;
    int now_ = 2;
    float t_ = 6, flash_ = 0;
    std::vector<uint32_t> px_;
    int made_ = -1;
    static bool open(const Play& p) { return p.hour >= 9 && p.hour < 17.5f; }
public:
    bool step(Play&, bool, uint32_t, uint32_t, float) override { return false; }
    void idle(Play& p, float dt) override {
        if (!sign_.there) sign_ = p.mark("pr_led");
        p.music = "amb_bank"; p.music_gain = .7f; memcpy(p.music_p, sign_.p, sizeof p.music_p);      // the hall itself
        flash_ = (std::max)(0.f, flash_ - dt);
        if (!open(p) || (t_ -= dt) > 0) return;
        t_ = 16 + 24 * p.unit();
        static const int next[7] = {2, 2, 3, 5, 2, 2, 2};       // two, three, five: the others are closed
        now_ = next[now_ % 7];
        flash_ = 2.4f;
        p.sound("pr_chime", sign_.p, .6f);
    }
    void show(Play& p, std::vector<roomgl::Extra>&, std::vector<roomgl::Screen>& s) override {
        if (!sign_.there) return;
        const bool lit = open(p) && !(flash_ > 0 && std::fmod(flash_, .6f) > .3f);
        const int want = lit ? now_ : 0;
        if (want != made_ || px_.empty()) {
            made_ = want;
            static const uint8_t row[6][7] = {{0, 0, 0, 0, 0, 0, 0}, {4, 12, 4, 4, 4, 4, 14}, {14, 17, 1, 6, 8, 16, 31}, {30, 1, 1, 14, 1, 1, 30}, {2, 6, 10, 18, 31, 2, 2}, {31, 16, 30, 1, 1, 17, 14}};
            constexpr int w = 64, h = 64;
            px_.assign(size_t(w) * h, 0xFF08080Cu);
            for (int j = 0; j < 7; ++j) for (int i = 0; i < 5; ++i) {
                const bool on = row[want % 6][j] >> (4 - i) & 1;
                for (int y = 0; y < 8; ++y) for (int x = 0; x < 8; ++x)
                    if ((x - 3.5f) * (x - 3.5f) + (y - 3.5f) * (y - 3.5f) < 12.5f) px_[size_t(4 + j * 8 + y) * w + size_t(12 + i * 8 + x)] = on ? 0xFF3040FFu : 0xFF141030u;
            }
        }
        roomgl::Screen q;
        q.room = p.at; q.picture = canvas("pr_led", 64, 64, px_, uint64_t(made_) + 1);
        if (q.picture < 0) return;
        float a[3], b[3], c[3];
        at_mark(sign_, -.12f, -.105f, 0, a); at_mark(sign_, .12f, -.105f, 0, b); at_mark(sign_, -.12f, .105f, 0, c);
        for (int k = 0; k < 3; ++k) { q.o[k] = a[k]; q.u[k] = b[k] - a[k]; q.v[k] = c[k] - a[k]; }
        q.glow = 1.3f; q.rough = .3f;
        s.push_back(q);
    }
};

// ------------------------------------------------------------------------------------------------ clocks of the post office and the station
// The hands stand there for the street as well (Dressed); big: as places_rail.py has the face.
void hands(const char* name, float big, int room, float hour, std::vector<roomgl::Extra>& out) {
    const Mark m = mark_of(name, "pr_clock");
    if (!m.there) return;
    const float h = std::fmod(hour + 24.f, 12.f), min = (h - std::floor(h)) * 60;
    float a[3], b[3];
    at_mark(m, 0, 0, .001f, a); at_mark(m, 0, 0, .006f * big, b);
    put(out, room, "pr_hand_h", a, m.yaw, -h / 12 * 2 * kPi, 0, big);
    put(out, room, "pr_hand_m", b, m.yaw, -min / 60 * 2 * kPi, 0, big);
}
void office_show(int room, float hour, int, float, std::vector<roomgl::Extra>& out) { hands("post_office", 1.f, room, hour, out); }
void hall_show(int room, float hour, int, float, std::vector<roomgl::Extra>& out) { hands("booking_hall", 1.62f, room, hour, out); }
const Dressed kOffice("post_office", office_show), kStation("booking_hall", hall_show);
class Clock final : public Thing {                          // what one hears of it
    Mark face_;
    float beat_ = 0;
    bool looked_ = false;
public:
    bool step(Play&, bool, uint32_t, uint32_t, float) override { return false; }
    void idle(Play& p, float dt) override {
        if (!looked_) { looked_ = true; face_ = p.mark("pr_clock"); }
        if ((beat_ += dt) < 1 || !face_.there) return;
        beat_ = std::fmod(beat_, 1.f);
        p.sound("d_tick", face_.p, .35f);
    }
};

// ------------------------------------------------------------------------------------------------ a word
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

#include "city_rooms_rail_hall.inl"
#include "city_rooms_rail_tea.inl"

std::unique_ptr<Thing> make_pr(const std::string& what, const float* p) {
    const auto is = [&](const char* s) { return what == s; };
    if (is("pr_card")) return std::make_unique<Write>();
    if (is("pr_slot")) return std::make_unique<Slot>();
    if (is("pr_draw")) return std::make_unique<Draw>();
    if (is("h_pr_weigh")) return std::make_unique<Weigh>();
    if (is("pr_call")) return std::make_unique<Call>();
    if (is("pr_clock")) return std::make_unique<Clock>();
    if (is("pr_clerk")) return std::make_unique<Told>(std::vector<std::string>{"pr_clerk_1", "pr_clerk_2", "pr_clerk_3", "pr_clerk_4", "pr_clerk_5"}, nullptr, p);
    if (is("bh_ann")) return std::make_unique<Announcer>();
    if (is("bh_flaps")) return std::make_unique<Board>();
    if (is("h_bh_ticket")) return std::make_unique<Buy>(p);
    if (is("bh_ride")) return std::make_unique<Arch>();
    if (is("bh_booth")) return std::make_unique<Booth>();
    if (is("bh_weigh")) return std::make_unique<Scales>();
    if (is("bh_locker")) return std::make_unique<Told>(std::vector<std::string>{"bh_locker_1", "bh_locker_2", "bh_locker_3", "bh_locker_4"}, "pr_locker", p);
    if (is("bh_clerk")) return std::make_unique<Told>(std::vector<std::string>{"bh_clerk_1", "bh_clerk_2", "bh_clerk_3", "bh_clerk_4", "bh_clerk_5"}, nullptr, p);
    if (is("h_rf_tea")) return std::make_unique<Serves>(true);
    if (is("h_rf_sand")) return std::make_unique<Serves>(false);
    if (is("rf_sit")) return std::make_unique<Sits>();
    if (is("rf_her")) return std::make_unique<Told>(std::vector<std::string>{"rf_her_1", "rf_her_2", "rf_her_3", "rf_her_4", "rf_her_5"}, nullptr, p);
    return nullptr;
}
const Registered kPost("pr_", make_pr), kHand("h_pr_", make_pr), kHall("bh_", make_pr), kWindow("h_bh_", make_pr), kRoom("rf_", make_pr), kUrn("h_rf_", make_pr);
}
}

// ---------------------------------------------------------------------------------------------- the photograph (render thread)
namespace rail {
namespace {
std::atomic<int> stage{0}, bound{0};                        // what is painted over the picture while she rides; where to
std::atomic<bool> cord{false};                              // she has pulled it: no word of a place she never saw
// The window or the dark, over everything; it comes and goes in a few pictures.
void carriage(int width, int height) {
    static int id = -1, has = 0;
    static float in = 0;
    static bool korean = false;
    const int s = stage.load();
    in += ((s ? 1.f : 0.f) - in) * .18f;
    if (s && (s != has || (s == 2 && play::ko() != korean))) {
        has = s; korean = play::ko();
        const auto px = s == 1 ? play::glass() : play::dark(bound.load(), !cord.load());
        if (id < 0) id = machgl::picture(play::kPw, play::kPh, px.data(), true); else machgl::repaint(id, px.data());
        in = (std::max)(in, s == 2 ? .6f : .2f);
    }
    if (!s && in < .02f) { has = 0; return; }
    if (id < 0) return;
    const float h = float((std::max)(height, width * play::kPh / play::kPw)), w = h * play::kPw / play::kPh;
    machgl::overlay({{id, (width - w) * .5f, (height - h) * .5f, w, h, in}}, width, height);
}
}
bool ticket(int& train, int& to) {
    const int k = play::ticket.load();
    if (k < 0) return false;
    train = k >> 2; to = k;
    return true;
}
std::wstring ticket_name(int to, bool korean) { return korean ? play::kTo[to & 7].ko : play::kTo[to & 7].en; }
void ticket_used() { const int k = play::ticket.exchange(-1); if (k >= 0) bound = k; cord = false; }
void aboard(int s) { stage = s < 0 || s > 2 ? 0 : s; if (s == 1) cord = false; }
void line(const char* key) {
    if (!strcmp(key, "bh_ride_cord")) cord = true;
#ifdef ROOMS_SAY
    rooms_say(key);
#endif
}
void over(int width, int height) {
    using namespace play;
    carriage(width, height);
    int want;
    { const std::lock_guard<std::mutex> hold(snap_gate); want = snap.want; }
    if (want < 0 || want > 3 || width < 64 || height < 64) return;
    using Int = void(WINAPI*)(unsigned, int*);
    using Read = void(WINAPI*)(int, int, int, int, unsigned, unsigned, void*);
    using Set = void(WINAPI*)(unsigned, int);
    using Bind = void(WINAPI*)(unsigned, unsigned);
    using Find = PROC(WINAPI*)(LPCSTR);
    static const HMODULE ogl = GetModuleHandleW(L"opengl32.dll");
    static const Find wgl = ogl ? reinterpret_cast<Find>(GetProcAddress(ogl, "wglGetProcAddress")) : nullptr;
    static const Int get = ogl ? reinterpret_cast<Int>(GetProcAddress(ogl, "glGetIntegerv")) : nullptr;
    static const Read read = ogl ? reinterpret_cast<Read>(GetProcAddress(ogl, "glReadPixels")) : nullptr;
    static const Set store = ogl ? reinterpret_cast<Set>(GetProcAddress(ogl, "glPixelStorei")) : nullptr;
    static const Bind frame = wgl ? reinterpret_cast<Bind>(wgl("glBindFramebuffer")) : nullptr, buffer = wgl ? reinterpret_cast<Bind>(wgl("glBindBuffer")) : nullptr;
    if (!get || !read || !store || !frame || !buffer) return;
    // The middle of the picture, upright.
    const int h = (std::min)(height, 1600) * 82 / 100, w = (std::min)(width, h * kSnapW / kSnapH), x0 = (width - w) / 2, y0 = (height - h) / 2;
    int drawn = 0, was = 0, align = 4, pack = 0;
    get(0x8CA6, &drawn); get(0x8CAA, &was); get(0x0D05, &align); get(0x88ED, &pack);
    frame(0x8CA8, unsigned(drawn)); buffer(0x88EB, 0); store(0x0D05, 4);
    std::vector<uint32_t> px(size_t(w) * size_t(h), 0);
    read(x0, y0, w, h, 0x1908, 0x1401, px.data());
    buffer(0x88EB, unsigned(pack)); store(0x0D05, align); frame(0x8CA8, unsigned(was));
    // Small, a little too bright, a little too yellow: chemistry in four minutes.
    std::vector<uint32_t> out(size_t(kSnapW) * kSnapH);
    for (int y = 0; y < kSnapH; ++y) for (int x = 0; x < kSnapW; ++x) {
        const int a = x * w / kSnapW, b = (std::max)(a + 1, (x + 1) * w / kSnapW), c = (kSnapH - 1 - y) * h / kSnapH, d = (std::max)(c + 1, (kSnapH - y) * h / kSnapH);
        float s[3] = {};
        int n = 0;
        for (int j = c; j < d && j < h; j += 2) for (int i = a; i < b && i < w; i += 2, ++n) { const uint32_t q = px[size_t(j) * size_t(w) + size_t(i)]; for (int k = 0; k < 3; ++k) s[k] += float(q >> (8 * k) & 255); }
        const float u = (float(x) / kSnapW - .5f) * 2, v = (float(y) / kSnapH - .5f) * 2, rim = 1 - .22f * (u * u + v * v) * .5f;
        static const float tone[3] = {1.06f, 1.0f, .84f};
        uint32_t o = 0xFF000000u;
        for (int k = 0; k < 3; ++k) {
            float t = s[k] / float((std::max)(1, n)) / 255.f;
            t = 1 - std::exp(-t * 2.1f);                    // the flash
            t = (std::min)(1.f, t * t * (3 - 2 * t) * 1.06f * rim * tone[k]);
            o |= uint32_t(t * 255) << (8 * k);
        }
        out[size_t(y) * kSnapW + size_t(x)] = o;
    }
    const std::lock_guard<std::mutex> hold(snap_gate);
    if (snap.want != want) return;                          // she has left meanwhile
    snap.px[want] = std::move(out);
    snap.done[want] = true;
    snap.want = -1;
}
}
} }
