// See city_mind_show.h.
#include "city_watch.h"
#include "city_mind_show.h"

#include <algorithm>
#include <cmath>

#include "city_citizens.h"
#include "city_net.h"
#include "common.h"

namespace trmod { namespace mindshow {
namespace {
using paint::Canvas;
// The colours of everything over the picture (look.h, docs/SCREEN.md).
constexpr uint32_t kInk = 0xFFF5F0E0, kSoft = 0xFFB4C0C6, kGold = 0xFFF0C86E, kGround = 0xD6101B24, kLine = 0x4AF5F0E0, kTrack = 0x2EF5F0E0;
constexpr float kWide = 424;                               // of the panel, at 1080
const wchar_t* face(bool ko) { return ko ? L"Malgun Gothic" : L"Segoe UI"; }
// Shorter, with three dots, if it does not fit.
std::wstring fit(Canvas& c, const std::wstring& s, const wchar_t* font, float px, float room, bool bold = false) {
    if (c.width(s, font, px, bold) <= room) return s;
    size_t n = s.size();
    while (n > 1 && c.width(s.substr(0, n) + L"\u2026", font, px, bold) > room) --n;
    while (n > 1 && s[n - 1] == L' ') --n;
    return s.substr(0, n) + L"\u2026";
}
uint32_t between(uint32_t a, uint32_t b, float f) {
    f = (std::max)(0.f, (std::min)(1.f, f));
    uint32_t o = 0;
    for (int i = 0; i < 32; i += 8) o |= uint32_t(float(a >> i & 255) * (1 - f) + float(b >> i & 255) * f + .5f) << i;
    return o;
}
// All is well: a quiet green; then amber; then red.
uint32_t health(float full) { return full > .5f ? between(0xFFD9A441, 0xFF86B08A, (full - .5f) * 3.2f) : between(0xFFD0483C, 0xFFD9A441, (full - .14f) * 2.8f); }
void bar(Canvas& c, float x, float y, float w, float h, float full, uint32_t col) {
    c.box(x, y, w, h, kTrack, h * .5f);
    if (full > .01f) c.box(x, y, (std::max)(h, w * (std::min)(1.f, full)), h, col, h * .5f);
}
}
uint32_t colour(uint8_t mood) {
    static const uint32_t c[minds::Moods] = {0xFFB9B7AC, 0xFFF2C14E, 0xFF8C9CC0, 0xFFE08E45, 0xFFDD5B4F, 0xFF6C93C4, 0xFFAE86D1, 0xFFE793A9, 0xFFD8B036, 0xFF74B98A};
    return c[mood < minds::Moods ? mood : 0];
}
Size word_size(float k) { return {int(640 * k), int(30 * k)}; }
Size panel_size(float k) { return {int((kWide + 8) * k), int(500 * k)}; }

int paint_word(Canvas& c, const Tag& t, float k, bool whole, bool ko) {
    const wchar_t* const font = face(ko);
    const float px = (ko ? 15.5f : 16.5f) * k, h = float(c.h), pad = 12 * k, dot = 5 * k;
    const float most = float(c.w) - 2 * pad - 6 * dot;
    const float a = c.width(t.word, font, px, true);
    const std::wstring why = whole && !t.why.empty() ? fit(c, t.why, font, px, most - a - 14 * k) : std::wstring();
    const float b = why.empty() ? 0.f : c.width(why, font, px) + 11 * k, wide = pad + 3.1f * dot + a + b + pad;
    c.box(0, 0, wide, h, kGround, h * .5f);
    c.disc(pad + dot * .9f, h * .5f, dot, dot, colour(t.tone));
    const float y = (h - px * 1.36f) * .5f;
    c.text(t.word, font, px, kInk, pad + 3.1f * dot, y, a + 40 * k, Canvas::LEFT, true);
    if (!why.empty()) c.text(why, font, px, kSoft, pad + 3.1f * dot + a + 11 * k, y, most);
    return int(wide + 1);
}
int paint_panel(Canvas& c, const Tag& t, float k, bool ko) {
    using namespace minds;
    const wchar_t* const font = face(ko);
    c.zoom(k);                                             // from here on as if the screen had 1080 lines
    const float w = kWide, x = 20, in = w - 2 * x;
    // First how high it will be: what is not there takes no room.
    const float h = 47 + 33 + (t.doing.empty() ? 0.f : 25.f) + (t.inner.empty() ? 0.f : 24.f) + 2 * (24 + 4 * 23) + 8 + 6 + 30 + 23 + 26 + (t.heard.empty() ? 0.f : t.from.empty() ? 24.f : 44.f) + 4;
    c.box(1, 1, w, h, kGround, 12);
    const float big = ko ? 21.f : 23.f, mid = ko ? 15.f : 16.f, fine = ko ? 13.f : 13.5f;
    wchar_t age[16];
    swprintf_s(age, ko ? L"%d\uc138" : L"%d", t.age);
    const float wa = c.width(age, font, mid);
    c.text(fit(c, t.name, font, big, in - wa - 14, true), font, big, kInk, x, 12, in, Canvas::LEFT, true);
    c.text(age, font, mid, kSoft, x, 19, in, Canvas::RIGHT);
    // ---- the word and its reason
    float y = 47;
    // First what anybody could see of it, then what is in him and why; people are polite, and seldom say so.
    c.disc(x + 5, y + 11, 5, 5, colour(t.tone));
    const std::wstring seen = t.word.empty() ? panel_word("composed", ko) : t.word;
    c.text(seen, font, mid, t.word.empty() ? kSoft : colour(t.tone), x + 18, y, in, Canvas::LEFT, true);
    if (!t.inner.empty()) {
        const float ws = c.width(seen, font, mid, true);
        if (t.hides) c.text(fit(c, panel_word("hides", ko), font, fine, in - 30 - ws), font, fine, kSoft, x + 28 + ws, y + 2, in);
        y += 24;
        const float wi = c.width(t.inner, font, mid, true);
        c.text(fit(c, t.inner, font, mid, in - 18, true), font, mid, kInk, x + 18, y, in, Canvas::LEFT, true);
        if (!t.why.empty() && wi < in - 70) c.text(fit(c, t.why, font, fine, in - 28 - wi), font, fine, kInk, x + 28 + wi, y + 2, in);
    }
    if (!t.doing.empty()) { y += 25; c.text(fit(c, t.doing, font, fine, in - 18), font, fine, kSoft, x + 18, y, in); }
    y += 33;
    // ---- what he needs: the fuller the better
    const float half = (in - 22) * .5f, label = ko ? 60.f : 72.f, feels = ko ? 76.f : 72.f;
    const auto head = [&](const char* key, float at, const std::wstring& end = std::wstring()) {
        const std::wstring s = panel_word(key, ko);
        c.text(s, font, fine, kGold, x, at, in, Canvas::LEFT, true);
        const float from = x + c.width(s, font, fine, true) + 10;
        const float to = end.empty() ? x + in : x + in - c.width(end, font, fine, true) - 9;
        if (!end.empty()) c.text(end, font, fine, 0xFFE08E45, x, at, in, Canvas::RIGHT, true);
        c.line(from, at + 10.5f, to, at + 10.5f, kLine, 1);
    };
    head("needs", y);
    y += 24;
    for (int i = 0; i < Needs; ++i) {
        const float cx = x + (i & 1 ? half + 22 : 0.f), cy = y + float(i / 2) * 23, full = 1 - float(t.s.need[i]) / 100;
        const bool worst = i == t.s.why_need && t.s.need[i] > 58;
        c.text(gauge_word(uint8_t(i), ko), font, fine, worst ? kInk : kSoft, cx, cy, label, Canvas::LEFT, worst);
        bar(c, cx + label, cy + 6.5f, half - label, 7, full, health(full));
    }
    y += 4 * 23 + 8;
    // ---- what he feels: the fuller the more
    head("feels", y);
    y += 24;
    static const uint32_t hue[Feelings] = {0xFFF2C14E, 0xFFDD5B4F, 0xFFAE86D1, 0xFF6C93C4, 0xFFC08A5A, 0xFFD8B036, 0xFFE793A9, 0xFF7FC3C7};
    for (int i = 0; i < Feelings; ++i) {                    // on one bar: paler what he feels, in full what shows of it
        const float cx = x + (i & 1 ? half + 22 : 0.f), cy = y + float(i / 2) * 23, felt = float(t.s.feel[i]) / 100, shows = float(t.s.shown[i]) / 100;
        c.text(feeling_word(uint8_t(i), ko), font, fine, felt > .3f ? kInk : kSoft, cx, cy, feels);
        bar(c, cx + feels, cy + 6.5f, half - feels, 7, felt, (hue[i] & 0xFFFFFFu) | 0x5C000000u);
        if (shows >= .02f) c.box(cx + feels, cy + 6.5f, (std::max)(7.f, (half - feels) * (std::min)(shows, 1.f)), 7, hue[i], 3.5f);
    }
    y += 4 * 23 + 6;
    for (int i = 0; i < 2; ++i) {
        const float cx = x + (i ? half + 22 : 0.f), v = float(i ? t.s.energy : t.s.stress) / 100;
        const std::wstring s = panel_word(i ? "spirits" : "weight", ko);
        const float wl = c.width(s, font, fine) + 9;
        c.text(s, font, fine, kSoft, cx, y, half);
        bar(c, cx + wl, y + 6.5f, half - wl, 7, v, i ? 0xFF86B08A : between(0xFFB9B7AC, 0xFFE08E45, v * 1.6f));
    }
    y += 30;
    // ---- she and he
    head("you", y, t.mix);
    y += 23;
    {   // what stands out, four at most: one can look up to her and be afraid of her
        const int v[8] = {t.b.trust, t.b.liking, t.b.respect, t.b.fear, t.b.debt, t.b.admiration, t.b.envy, t.b.wariness};
        int order[8] = {0, 1, 2, 3, 4, 5, 6, 7};
        std::stable_sort(order, order + 8, [&](int a, int b) { return std::abs(v[a]) > std::abs(v[b]); });
        float cx = x;
        for (int n4 = 0; n4 < 4; ++n4) {
            const int i = order[n4];
            if (std::abs(v[i]) < 4) { if (!n4) c.text(panel_word("stranger", ko), font, fine, kSoft, x, y, in); break; }
            wchar_t n[16];
            swprintf_s(n, L" %+d", v[i]);
            const std::wstring s = scale_word(uint8_t(i), ko);
            const float a = c.width(s, font, fine);
            const bool bad = i == 3 || i == 4 || i > 5 ? v[i] > 0 : v[i] < 0;
            c.text(s, font, fine, kSoft, cx, y, in);
            c.text(n, font, fine, bad ? 0xFFE08E45 : 0xFF9CC79F, cx + a, y, in, Canvas::LEFT, true);
            cx += a + c.width(n, font, fine, true) + 11;
        }
    }
    y += 26;
    if (!t.heard.empty()) {
        const std::wstring s = panel_word(t.from.empty() ? "saw" : "heard", ko);
        c.text(s, font, fine, kGold, x, y, in, Canvas::LEFT, true);
        const float a = c.width(s, font, fine, true) + 9;
        c.text(fit(c, t.heard, font, fine, in - a), font, fine, kInk, x + a, y, in);
        if (!t.from.empty()) c.text(fit(c, panel_word("from", ko) + L" " + t.from, font, fine, in), font, fine, kSoft, x, y + 20, in, Canvas::RIGHT);
    }
    return int(std::ceil((h + 3) * k));
}

// ------------------------------------------------------------------------------------------------ bodies
namespace {
using namespace city;
constexpr float kM = 434;
// The face that goes with what he does, or with what he feels most.
void face(const minds::State& f, uint8_t act, PersonState& s) {
    using namespace minds;
    float most = 0;
    s.mien = MienPlain;
    for (int i = 0; i < Feelings; ++i) {
        const float v = float(f.shown[i]) / 70;
        if (v > most) { most = v; s.mien = uint8_t(MienJoy + i); }
    }
    if (f.need[Comfort] > 78 && most < .3f) { s.mien = MienPain; most = .3f; }
    if (f.seems == Tired && most < .35f) { s.mien = MienTired; most = .3f + .01f * f.sign; }
    if (most < .08f && f.stress > 60) { s.mien = MienThought; most = .3f; }
    // What he swallows is a tight mouth at most; whom he speaks to gets a smile that is not felt.
    if (most < .30f && float((std::max)(f.feel[Anger], (std::max)(f.feel[Fear], f.feel[Shame]))) > 30) { s.mien = MienTight; most = .3f + .004f * f.feel[Anger]; }
    if ((act == ActTalkRelaxed || act == ActHearRelaxed || act == ActNod || act == ActSorry || act == ActInvite || act == ActYes) && most < .4f) { s.mien = MienPolite; most = .5f; }
    const auto make = [&](uint8_t m, float v) { s.mien = m; most = (std::max)(most, v); };
    switch (act) {
    case ActLaugh: case ActLaughLow: case ActLaughLoud: case ActCheer: case ActClap: case ActDance: case ActChairLaugh: make(MienJoy, .8f); break;
    case ActGrief: case ActTalkSad: case ActHearSad: make(MienSorrow, .7f); break;
    case ActTalkAngry: case ActHearAngry: make(MienAnger, .7f); break;
    case ActTalkNervous: case ActHearNervous: case ActCower: case ActFlee: make(MienFear, act == ActCower || act == ActFlee ? .8f : .4f); break;
    case ActTalkExcited: case ActHearExcited: case ActWave: make(MienJoy, .5f); break;
    case ActThink: case ActChairThink: case ActPapers: case ActNote: make(MienThought, .5f); break;
    case ActYawn: case ActChairYawn: make(MienTired, .7f); break;
    default: break;
    }
    s.felt = uint8_t((std::min)(1.f, .25f * (most > .08f) + most) * 255);
}
}
void dress(int slot, const walkers::Walker& w, Act own, double seconds, const minds::Now& now, PersonState& s) {
    s.act = w.act != minds::kActNone ? w.act : w.as != minds::kActNone && (w.doing == walkers::Walk || w.doing == walkers::Hurry) ? w.as : uint8_t(own);
    if (s.act >= kActs) s.act = uint8_t(own);              // an act the people have not learnt yet
    if (w.act == minds::kActNone && w.with >= 0 && w.doing == walkers::Talk && minds::seen(slot)) s.act = ActStand;         // he waits for the one he goes with
    s.manner = w.manner < kManners ? w.manner : uint8_t(MannerPlain);
    if (const minds::State* f = minds::seen(slot)) {
        face(*f, s.act, s);
        // A mood in his walk only as far as it shows; how he is made, and that he is in a hurry, one sees whole.
        const bool mood = s.manner == MannerTired || s.manner == MannerLow || s.manner == MannerCross || s.manner == MannerMerry || s.manner == MannerNervous;
        if (mood) s.bears = uint8_t((std::min)(255, 40 + 34 * int(f->sign) / 10));
    }
    if (w.eyes == minds::LookLara && !watch::busy_with(w.id) && w.act != ActDoubleTake && !(w.extra & walkers::Child)) s.signs = SignAway;             // one does not stare
    if (w.eyes == minds::LookLara) {                       // whoever looks at her shows what he thinks of her: two things at once, if it is two
        const minds::Bond b = minds::bond(w.id);
        const auto shows = [&](uint8_t mien, int much) { s.mien = mien; s.felt = uint8_t((std::min)(255, 60 + 2 * much)); };
        if (b.liking < -45) shows(MienHatred, -b.liking / 2);
        else if (b.fear > 22 && b.admiration > 30) shows(MienAwe, b.fear / 2);
        else if (b.fear > 22) shows(MienTight, b.fear);
        else if (b.envy > 34 && b.envy > b.admiration - 14) shows(MienPolite, b.envy);
        else if (b.admiration > 44) shows(MienPolite, b.admiration / 2);
    }
    if (const minds::Perform* p = minds::performing(w.id)) if (p->mien && p->mien < kMiens) { s.mien = p->mien; s.felt = p->felt; }
    // Where head and eyes go.
    const float x = w.now.x, y = w.now.y, z = w.now.z;
    const auto ahead = [&](float turn, float far_, float up) { s.look[0] = x + std::sin(w.now.yaw + turn) * far_ * kM; s.look[1] = y + up * kM; s.look[2] = z + std::cos(w.now.yaw + turn) * far_ * kM; };
    s.flags |= PersonLooks;
    switch (w.eyes) {
    case minds::LookAt: {
        float a = 0, b = 0;
        if (minds::where_is(w.at, a, b)) {
            const bool down = s.act == ActKneelDown || s.act == ActKneel || s.act == ActKneelUp || s.act == ActCover || s.act == ActStoop || s.act == ActAghast || s.act == ActGrief;
            s.look[0] = a; s.look[1] = y + (minds::at_slot(w.at) ? 1.55f : down ? .2f : 1.3f) * kM; s.look[2] = b; break;
        }
        s.flags &= uint8_t(~PersonLooks);
        break;
    }
    case minds::LookLara: s.look[0] = now.x; s.look[1] = now.y + 1.6f * kM; s.look[2] = now.z; break;
    case minds::LookUp: ahead(.2f, 5, 6); break;
    case minds::LookDown: ahead(.1f, 1.3f, .1f); break;
    case minds::LookBack: ahead(2.4f, 6, 1.5f); break;
    case minds::LookAway: ahead(w.id & 1 ? 1.1f : -1.1f, 9, 1.5f); break;
    case minds::LookAround: ahead(1.15f * float(std::sin(seconds * .9 + w.id % 7)), 9, 1.5f); break;
    default: s.flags &= uint8_t(~PersonLooks); break;
    }
}

// How high the crown of his head is over the ground, metres: his own height, and what he is doing with it.
float crown(float tall, uint8_t act) {
    using namespace city;
    switch (act) {
    case ActSit: case ActSitRead: case ActSitTalk: case ActChairStill: case ActTable: case ActTableTalk: case ActTableHear: case ActTableThink: case ActTableDrink: case ActTableEat: return .46f + .52f * tall;
    case ActStoop: return .70f * tall;
    case ActCower: return .66f * tall;
    case ActBrowse: case ActLean: case ActRail: return .97f * tall;
    default: return act >= ActChair && act <= ActChairLaugh ? .46f + .52f * tall : tall;
    }
}
constexpr float kFar = 18, kOver = .12f;                   // metres: no word beyond, and how far over the hair
constexpr int kLooked = 22;                                // so many are looked at for the twelve

void gather(const walkers::Walkers& folk, const minds::Now& now, const minds::World& world, float ey, int /*level*/, bool ko, std::vector<Tag>& out) {
    using namespace minds;
    static uint32_t tick = 0, focus = ~0u;
    static float held = 0;
    static struct Seen { uint32_t who = ~0u; bool sees = false; } seen_[64];
    // What is said of somebody is thought about twice a second, not thirty times.
    static struct Told { uint32_t who = ~0u, tick = 0; bool ko = false; Telling t; std::wstring way; } told_[64];
    ++tick;
    struct Near { int slot; float d, aim; } best[kLooked + 1];
    int n = 0;
    (void)folk;
    for (int i = 0; i < bodies(); ++i) {
        const auto& w = body(i);
        if (w.doing == walkers::Away || indoors(i) != (now.room >= 0)) continue;       // not through the wall
        const float dx = w.now.x - now.ex, dz = w.now.z - now.ez, d = std::hypot(dx, dz) / kM;
        if (d > kFar || d < 1.f) continue;
        const float aim = (dx * now.lx + dz * now.lz) / (d * kM);
        if (aim < .5f) continue;
        int at = n < kLooked ? n++ : kLooked;
        for (; at > 0 && best[at - 1].d > d; --at) if (at < kLooked) best[at] = best[at - 1];
        if (at < kLooked) best[at] = {i, d, aim};
    }
    // Looked at: nearest to the middle of the picture; it takes a moment to look at somebody else.
    float most = .955f;
    int looked = -1;
    out.clear();
    out.reserve(kLooked);
    for (int k = 0; k < n; ++k) {
        const auto& w = body(best[k].slot);
        const State* f = minds::seen(best[k].slot);
        Glance g;
        if (!f || !glance(best[k].slot, g)) continue;
        Seen& s = seen_[w.id % 64];
        const unsigned look = city::people_look(world.book->look(w.id, w.purpose == walkers::ToWork || w.purpose == walkers::ToSchool), w.look);
        const float up = (crown(city::people_height(look), w.act != kActNone ? w.act : w.doing == walkers::Sit ? uint8_t(city::ActSit) : uint8_t(city::ActStand)) + kOver) * kM;
        if (s.who != w.id || (tick + w.id) % 6 == 0) {
            const float a[3] = {now.ex, ey, now.ez}, b[3] = {w.now.x, w.now.y + up, w.now.z};
            s = {w.id, now.room >= 0 || (world.wall ? !world.wall(a, b) : world.net->sees(a[0], a[2], b[0], b[2]))};      // in a room the card alone says what stands between
        }
        Told& q = told_[w.id % 64];
        if (q.who != w.id || q.ko != ko || tick - q.tick > 14) { q.who = w.id; q.tick = tick - w.id % 7; q.ko = ko; q.t = telling(g, ko); q.way = going(g, ko); }
        Tag t;
        t.who = w.id;
        t.metres = best[k].d;
        t.sees = s.sees;
        const float from[3] = {w.was.x, w.was.y + up, w.was.z}, to[3] = {w.now.x, w.now.y + up, w.now.z};
        for (int j = 0; j < 3; ++j) { t.was[j] = from[j]; t.now[j] = to[j]; }
        t.s = *f;
        t.b = *g.bond;
        t.word = q.t.word;
        t.why = q.t.why;
        t.tone = q.t.tone;
        t.doing = q.way;
        // A tight mouth is not to be seen across the square: a word stands there from as far as what it says could be seen.
        t.tells = !t.word.empty() && best[k].d < 2.5f + 1.15f * (q.t.strength - kSign);
        if (!t.tells) t.word.clear();
        const float score = best[k].aim + (w.id == focus ? .02f : 0.f) - .0016f * best[k].d;
        if (t.sees && best[k].d < 15 && score > most) { most = score; looked = int(out.size()); }
        out.push_back(std::move(t));
    }
    const uint32_t who = looked >= 0 ? out[size_t(looked)].who : ~0u;
    if (who != focus && (held += 1 / 30.f) > (focus == ~0u ? .12f : .35f)) { focus = who; held = 0; }
    if (who == focus) held = 0;
    for (Tag& t : out) {
        t.focus = t.who == focus;
        const auto shorter = [&](std::wstring& s) {         // of himself he is not told the whole name
            const std::wstring whole = world.book->name(t.who, ko), first = whole.substr(0, whole.find(L' '));
            for (size_t i; !whole.empty() && whole != first && (i = s.find(whole)) != std::wstring::npos;) s.replace(i, whole.size(), first);
            const std::wstring her = ko ? L"\uba38\ub9ac \ub54b\uc740 \uc5ec\uc790" : L"the woman with the plait", lara = ko ? L"\ub77c\ub77c" : L"Lara";
            for (size_t i; (i = s.find(her)) != std::wstring::npos;) s.replace(i, her.size(), lara);
        };
        if (!t.focus) { t.why.clear(); continue; }
        static struct Inner { uint32_t who = ~0u, tick = 0; bool ko = false; Telling t; } in_;
        if (in_.who != t.who || in_.ko != ko || tick - in_.tick > 14) {
            Glance g;
            in_.who = t.who; in_.tick = tick; in_.ko = ko; in_.t = Telling();
            if (glance(slot_of(t.who), g)) in_.t = inside(g, ko);
        }
        t.inner = in_.t.word;
        t.why = in_.t.why;
        t.hides = !t.inner.empty() && t.s.sign < kSign;
        shorter(t.inner);
        shorter(t.why);
        t.name = world.book->name(t.who, ko);
        t.age = world.book->age(t.who);
        t.b = bond(t.who);
        t.mix = mixture_word(t.b, ko);
        News v[1];
        if (heard(t.who, now.minute, v, 1)) {
            t.heard = deed_words(v[0].deed, v[0].twist, ko);
            shorter(t.heard);
            if (v[0].hops) t.from = v[0].from == kNobody ? panel_word("news", ko) : world.book->name(as_citizen(v[0].from), ko);
        }
    }
}

// ------------------------------------------------------------------------------------------------ pictures
namespace {
struct Picture {
    int id = -1, used = 0, high = 0;                       // the width and height painted
    uint32_t who = ~0u;
    uint64_t of = 0;
    float alpha = 0, x = 0, y = 0;
    double seen = -1;
};
constexpr int kWords = 18;
struct {
    Picture word[kWords], panel;
    int line = -1, dot = -1;                               // from the panel or the word to him
    float k = 0;
    double last = 0;
    // whether something stands before their heads, as the card saw it some pictures ago
    uint32_t who[kLooked] = {};
    int8_t seen[kLooked] = {};
    int probed = 0;
} pic;
uint64_t mix(uint64_t h, uint64_t v) { return (h ^ v) * 1099511628211ull; }
uint64_t of_words(const std::wstring& s, uint64_t h) { for (wchar_t c : s) h = mix(h, c); return h; }
bool clip_of(const float* rows, const float* proj, const double* base, const float* p, float* c) {
    // The level's axes: x, y down, z; the city's are x, y up, z.
    const double q[3] = {base[0] + p[0], base[1] - p[1], base[2] + p[2]};
    float e[3];
    for (int r = 0; r < 3; ++r) e[r] = float(rows[4 * r] * (q[0] - rows[3]) + rows[4 * r + 1] * (q[1] - rows[7]) + rows[4 * r + 2] * (q[2] - rows[11]));
    for (int r = 0; r < 4; ++r) c[r] = proj[r] * e[0] + proj[4 + r] * e[1] + proj[8 + r] * e[2] + proj[12 + r];
    return c[3] > 60;
}
bool project(const float* rows, const float* proj, const double* base, const float* p, int w, int h, float& x, float& y, float& depth) {
    float c[4];
    if (!clip_of(rows, proj, base, p, c)) return false;
    x = (c[0] / c[3] * .5f + .5f) * float(w);
    y = (.5f - c[1] / c[3] * .5f) * float(h);
    depth = c[3];
    return x > -.1f * float(w) && x < 1.1f * float(w) && y > -.1f * float(h) && y < 1.1f * float(h);
}
}
void probe(const std::vector<Tag>& tags, const float* rows, const float* proj, const double* base, float share, int W, int H) {
    float clip[kLooked][4];
    int n = 0;
    for (const Tag& t : tags) {
        if (n == kLooked || !t.sees) continue;
        float at[3];
        for (int i = 0; i < 3; ++i) at[i] = t.was[i] + (t.now[i] - t.was[i]) * share;
        at[1] -= (kOver - .035f) * kM;                     // a hand's breadth over the hair: his own head is not before it
        if (!clip_of(rows, proj, base, at, clip[n])) continue;
        pic.who[n++] = t.who;
    }
    pic.probed = n;
    machgl::probe(pic.who, clip, n, 5.f / float((std::max)(W, 1)), 5.f / float((std::max)(H, 1)), pic.seen);
}
void forget_pictures() { for (Picture& p : pic.word) p = Picture(); pic.panel = Picture(); pic.k = 0; pic.line = pic.dot = -1; pic.probed = 0; }
void sprites(const std::vector<Tag>& tags, int level, bool ko, const float* rows, const float* proj, const double* base, float share, int W, int H, double seconds, std::vector<machgl::Sprite>& out) {
    const float k = (std::max)(1.f, float(H) / 1080 * 1.35f), dt = float((std::min)(.1, (std::max)(0., seconds - pic.last)));
    pic.last = seconds;
    const Size sw = word_size(k), sp = panel_size(k);
    if (pic.k != k) {                                      // another size of the screen: painted anew, not stretched
        const std::vector<uint32_t> none(size_t((std::max)(sw.w * sw.h, sp.w * sp.h)), 0);
        for (Picture& p : pic.word) { p = Picture(); p.id = machgl::picture(sw.w, sw.h, none.data(), false); }
        pic.panel = Picture();
        pic.panel.id = machgl::picture(sp.w, sp.h, none.data(), false);
        const uint32_t gold[4] = {0xFF6EC8F0, 0xFF6EC8F0, 0xFF6EC8F0, 0xFF6EC8F0};              // r in the low byte
        pic.line = machgl::picture(2, 2, gold, false);
        const int d = int(12 * k);
        paint::Canvas c(d, d);
        c.disc(d * .5f, d * .5f, d * .46f, d * .46f, kGround);
        c.disc(d * .5f, d * .5f, d * .30f, d * .30f, kGold);
        pic.dot = machgl::picture(d, d, c.rgba().data(), false);
        pic.k = k;
    }
    int paints = 2, shown = 0;                             // no more than so many painted in one picture; words out so far
    struct Box { float x, y, w, h; };
    std::vector<Box> taken;
    std::vector<machgl::Sprite> behind;
    const float hair = (std::max)(1.f, std::floor(1.4f * k)), dot = std::floor(12 * k);
    // The one looked at has the first place, then the nearest: they are in that order already.
    std::vector<const Tag*> order;
    order.reserve(tags.size());
    for (const Tag& t : tags) if (t.focus) order.push_back(&t);
    for (const Tag& t : tags) if (!t.focus) order.push_back(&t);
    for (const Tag* tp : order) {
        const Tag& t = *tp;
        float at[3], x = 0, y = 0, depth = 0;
        for (int i = 0; i < 3; ++i) at[i] = t.was[i] + (t.now[i] - t.was[i]) * share;
        bool free_ = true;
        for (int i = 0; i < pic.probed; ++i) if (pic.who[i] == t.who) free_ = pic.seen[i] != 0;
        const bool on = level > 0 && project(rows, proj, base, at, W, H, x, y, depth) && t.sees && free_;
        const bool panel = level > 1 && t.focus, whole = t.focus;
        const float want = !on ? 0.f : whole ? 1.f : (std::min)(1.f, (std::max)(0.f, (kFar - t.metres) / 5)) * .9f;
        if (panel) {
            Picture& p = pic.panel;
            const bool other = p.who != t.who;
            uint64_t h = of_words(t.why, of_words(t.heard, of_words(t.name, of_words(t.doing, of_words(t.inner, of_words(t.word, 77 + ko + 2 * t.hides))))));
            for (uint8_t v : t.s.need) h = mix(h, v / 2);
            for (uint8_t v : t.s.feel) h = mix(h, v / 2);
            for (uint8_t v : t.s.shown) h = mix(h, v / 2);
            h = mix(mix(h, t.s.mood), uint64_t(uint8_t(t.b.trust)) << 16 | uint64_t(uint8_t(t.b.liking)) << 8 | uint8_t(t.b.fear) | uint64_t(uint8_t(t.b.admiration)) << 24 | uint64_t(uint8_t(t.b.envy)) << 32 | uint64_t(uint8_t(t.b.wariness)) << 40);
            if (h != p.of && (other || seconds - p.seen > .4) && paints > 0) {
                paint::Canvas c(sp.w, sp.h);
                p.high = paint_panel(c, t, k, ko);
                machgl::repaint(p.id, c.rgba().data());
                p.of = h;
                p.seen = seconds;
                if (other) p.alpha = 0;
                p.who = t.who;
                --paints;
            }
            if (p.who == t.who) p.alpha += (want - p.alpha) * (std::min)(1.f, dt * 9);
            // Beside him, on the side where there is room; it follows softly and stands still when he does.
            const bool right = x < float(W) * .60f && !town_editing();      // while she talks her answers stand at the right
            const float body = float(H) / depth * .62f * kM * std::fabs(proj[5]) * .5f, px = (std::max)(18 * k, (std::min)(float(W - sp.w) - 18 * k, right ? x + body + 14 * k : x - body - 14 * k - float(sp.w))),
                        py = (std::max)(18 * k, (std::min)(float(H - p.high) - 18 * k, y - 26 * k));
            if (other || p.alpha < .05f) { p.x = px; p.y = py; }
            const float f = (std::min)(1.f, dt * 8);
            p.x += (px - p.x) * f;
            p.y += (py - p.y) * f;
            if (p.alpha > .01f) {                          // a line from his name to his head, so that nobody asks whose it is
                const float ly = std::floor((std::max)(p.y + 24 * k, (std::min)(p.y + float(p.high) - 24 * k, y))), edge = right ? p.x + 2 * k : p.x + float(sp.w) - 4 * k;
                const float a = (std::min)(edge, x), b = (std::max)(edge, x);
                if (b - a > 8 * k) out.push_back({pic.line, std::floor(a), ly, std::floor(b - a), hair, .8f * p.alpha});
                if (std::fabs(ly - y) > 5 * k) out.push_back({pic.line, std::floor(x - hair * .5f), (std::min)(ly, std::floor(y)), hair, std::floor(std::fabs(ly - y)), .8f * p.alpha});
                out.push_back({pic.dot, std::floor(x - dot * .5f), std::floor(y - dot * .5f), dot, dot, p.alpha});
                out.push_back({p.id, std::floor(p.x + .5f), std::floor(p.y + .5f), float(sp.w), float(sp.h), p.alpha});
                taken.push_back({p.x, p.y, float(sp.w), float(p.high)});
                taken.push_back({x - dot, y - dot, 2 * dot, 2 * dot});
            }
            continue;
        }
        if (t.word.empty()) continue;
        // The word: its own picture as long as he is about.
        Picture* p = nullptr;
        for (Picture& q : pic.word) if (q.who == t.who) p = &q;
        if (!p) {
            if (want <= 0) continue;
            p = &pic.word[0];
            for (Picture& q : pic.word) if (q.seen < p->seen) p = &q;
            if (seconds - p->seen < .05) continue;
            p->who = t.who;
            p->alpha = 0;
            p->of = 0;
        }
        p->seen = seconds;
        const uint64_t h = mix(of_words(t.word, whole ? of_words(t.why, 5) : 7), ko);
        if (h != p->of && paints > 0 && want > 0) {
            paint::Canvas c(sw.w, sw.h);
            p->used = paint_word(c, t, k, whole, ko);
            machgl::repaint(p->id, c.rgba().data());
            p->of = h;
            --paints;
        }
        // Right over the hair. Where a nearer one is already it goes up a little, with a hair line down; where that is not
        // enough it is left out.
        const float foot = y - 1 * k;
        Box b = {std::floor(x - float(p->used) * .5f), foot - float(sw.h), float(p->used), float(sw.h)};
        bool room = shown < kTags;
        for (int tries = 0; tries < 4 && room; ++tries) {
            bool moved = false;
            for (const Box& q : taken) if (b.x < q.x + q.w + 5 * k && b.x + b.w + 5 * k > q.x && b.y < q.y + q.h + 3 * k && b.y + b.h + 3 * k > q.y) { b.y = q.y - b.h - 4 * k; moved = true; }
            if (!moved) break;
        }
        const float lifted = foot - float(sw.h) - b.y;
        room = room && lifted < 1.9f * float(sw.h) && b.y > 4 * k;
        if (p->of) p->alpha += ((room ? want : 0.f) - p->alpha) * (std::min)(1.f, dt * 8);
        if (!on || p->alpha < .03f || !room) { if (!room) p->alpha = (std::max)(0.f, p->alpha - dt * 5); if (p->alpha < .03f || !on || !room) continue; }
        ++shown;
        taken.push_back(b);
        if (lifted > 3 * k) behind.push_back({pic.line, std::floor(x - hair * .5f), std::floor(b.y + b.h), hair, std::floor(foot - b.y - b.h + 6 * k), .7f * p->alpha});
        behind.push_back({p->id, b.x, std::floor(b.y + .5f), float(sw.w), float(sw.h), p->alpha});
    }
    bool still = false;
    for (const Tag& t : tags) still = still || (level > 1 && t.focus);
    if (!still) pic.panel.alpha = level < 2 ? 0.f : pic.panel.alpha * (1 - (std::min)(1.f, dt * 9));
    out.insert(out.begin(), behind.rbegin(), behind.rend());
}
} }
