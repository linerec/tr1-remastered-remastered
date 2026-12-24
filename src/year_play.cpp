// See year_play.h.
#define NOMINMAX
#include "year_play.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>

#include "almanac.h"
#include "city_gl.h"
#include "city_physics.h"
#include "city_sound.h"
#include "exchange.h"
#include "machine_kit.h"
#include "machine_synth.h"
#include "year.h"
#include "year_places.h"
#include "year_show.h"

namespace trmod {
void log(const char* fmt, ...);
namespace yearplay {
namespace {
using kit::V3;
constexpr float M_ = 434, B = 1024, kPi = 3.14159265f;
struct Row { const char* key; float hz, size, pace; const wchar_t *who, *who_ko, *en, *ko; };
const Row kRow[] = {
#include "year_words.inl"
};
const struct { const wchar_t *en, *ko; } kBoard[] = {
#include "year_boards.inl"
};
int row_of(const char* key) {
    for (int i = 0; i < int(sizeof kRow / sizeof *kRow); ++i) if (!strcmp(kRow[i].key, key)) return i;
    return -1;
}
int on(int month, int day) { return almanac::day_of(month, day); }
float roll(uint32_t n) { n ^= n >> 15; n *= 2246822519u; n ^= n >> 13; n *= 3266489917u; n ^= n >> 16; return float(n & 0xFFFFu) / 65535.f; }
float ease(float x) { x = (std::min)(1.f, (std::max)(0.f, x)); return x * x * (3 - 2 * x); }

struct Said { int row; V3 at; bool close, wall; double gap; float reach; };
struct Due { double when; const char* sound; V3 at; float gain; };
enum Offer { NOTHING, TAG_, TUESDAY, MUSEUM, SHUT, SCOPE, MOON };
enum Inside { OUT_, ROOM_, EYEPIECE };
struct State {
    double now = 0, last = 0;
    std::deque<Said> next;
    Line line;
    double line_from = 0, free_at = 0;                     // when the line began, when the next one may
    unsigned serial = 0;
    std::vector<Due> due;
    std::vector<Hint> hint;
    Offer offer = NOTHING;
    int offered = -1;
    float off = 0, metres = 0;                             // of what is offered: from her facing, and away
    yearshow::Told told;
    // ---- inside
    Inside in = OUT_;
    int view = 0;
    double since = 0, look_at = 0;
    V3 scope, target;
    float zoom = .1f;
    int heard = 0;                                         // of the views: whose line has been said this time
    // ---- the wireless
    double tune_from = -99;
    V3 tune_at;
    // ---- nights
    float hour = -1;
    int day = -1, closed = 0, morse = 0, moon = 0;         // how far each has got
    double moon_at = -99, told_at = -99;
    const wchar_t* board = nullptr;
} st;

// kept().reserve: 0 what she carries, plus one; 1 how far the talk in the museum has got; 2 bits: said once
int32_t& carry() { return year::kept().reserve[0]; }
int32_t& stage() { return year::kept().reserve[1]; }
int32_t& once() { return year::kept().reserve[2]; }

void speak(const char* key, V3 at, bool close = false, double gap = .35, bool wall = false, float reach = 9000) {
    const int r = row_of(key);
    if (r < 0) { log("year: no words for %s", key); return; }
    st.next.push_back({r, at, close, wall, gap, reach});
}
void hush() { st.next.clear(); st.line = Line(); st.free_at = 0; }
void sound(const char* name, V3 at, float gain = 1, double in = 0) { st.due.push_back({st.now + in, name, at, gain}); }
bool quiet() { return !st.line.serial && st.next.empty(); }
void hint(const wchar_t* key, const wchar_t* en, const wchar_t* ko) { st.hint.push_back({key, en, ko}); }

int touched() { int n = 0; for (int i = 0; i < yearshow::kTags; ++i) n += year::kept().tags[0] >> i & 1; return n; }
V3 of(const yearshow::Place& p, float up = 0) { return {p.p[0], p.p[1] + up, p.p[2]}; }

// ------------------------------------------------------------------------------------------------ the labelled things
void touch(int id) {
    const yearshow::Place p = yearshow::tag_place(id);
    if (!p.there) return;
    const int day = year::today();
    const V3 at = of(p, 420);
    hush();
    st.told.active = id;
    st.told.since = yearshow::seconds();
    auto& kept = year::kept();
    const bool again = kept.tags[0] >> id & 1;
    kept.tags[0] |= 1u << id;
    year::keep();
    switch (id) {
    case 0: speak("video", at); speak("video2", at); break;
    case 1:
        for (double q : {.9, 1.9}) { (void)q; }
        machsnd::shot(machsnd::COIN_TRAY, .5f, .5f);
        if (day >= on(9, 1)) speak("coin2", at, false, 1.4); else speak("coin", at, false, 1.4);
        break;
    case 2: machsnd::shot(machsnd::CARD_READ, .4f, .4f); speak("card", at, false, .6); speak("card2", at, false, .8); break;
    case 3: sound("hit_steel", at, .3f, .2); speak("sign", at, false, .7); speak("sign2", at); break;
    case 4: for (int i = 0; i < 7; ++i) sound("hit_plastic", at, .35f, .1 + .33 * i); speak(day >= on(8, 1) ? "sea2" : "sea", at, false, .9); break;
    case 5: machsnd::shot(machsnd::PAPER, .6f, .6f); if (day >= on(7, 1) && again) speak("spike2", at, false, .8); else speak("spike", at, false, .8); break;
    case 6: sound("chain", at, .25f); speak("lead", at, false, 1.2); speak("lead2", at, false, 1.6); break;
    case 7: sound("hit_cloth", at, .5f); speak("deckchair", at, false, .6); speak("deckchair2", at); break;
    case 8: for (int i = 0; i < 5; ++i) sound("bell_school", at, 1, .35 + .56 * i); speak("bell", at, false, 3.6); break;
    case 9: sound("wave", at, .7f); sound("gull_long", at + V3{0, 1500, 3000}, .8f, 1.5); speak("boat", at, false, 1.0); speak("boat2", at, false, .9); break;
    case 10: machsnd::shot(machsnd::TV_ON, .3f, .3f); st.tune_from = st.now; st.tune_at = at; speak("wireless", at, false, 4.2); break;
    case 11: sound("scrape_stone", at, .6f, .2); speak("pot", at, false, .9); speak("pot2", at, false, 1.7); sound("hit_stone", at, .4f, 6.3); break;
    case 12: sound("ball", at, .8f, .3); sound("roar", at + V3{9000, 400, 0}, .55f, .8); speak("boots", at, false, 2.2); speak("boots2", at, false, .9); break;
    case 13: sound("bottles", at, .5f); speak(day >= on(12, 20) ? "milk2" : "milk", at, false, .7); break;
    default: break;
    }
}

// ------------------------------------------------------------------------------------------------ telescopes
// Where one points: the moon or the comet if there is one to be seen, else the top of the Minster.
bool aim(V3 from) {
    const int day = year::today();
    const float hour = year::hour();
    const double jd = almanac::julian(day, hour);
    const auto moon = almanac::moon_sight(jd);
    const auto comet = almanac::look(almanac::comet(jd).at, jd);
    const float night = year::light(daylight::clock_ticks().load(std::memory_order_relaxed)).night;
    const auto way = [&](double az, double el) { return V3{float(std::sin(az) * std::cos(el)), float(std::sin(el)), float(std::cos(az) * std::cos(el))}; };
    st.scope = from;
    const auto open_ = [&](V3 d) {                           // no house between
        const V3 a = from + d * 300.f, b = from + d * 140000.f;
        const float p[3] = {a.x, a.y, a.z}, q[3] = {b.x, b.y, b.z};
        return !cityphys::ready() || !cityphys::ray(p, q, cityphys::SEE_FIXED).hit;
    };
    if (night > .35f && comet.el > .05 && almanac::comet_magnitude(jd) < 2. && open_(way(comet.az, comet.el))) { st.target = from + way(comet.az, comet.el + .035) * 60000.f; st.zoom = .105f; return true; }
    if (night > .2f && moon.el > .02 && almanac::moon_lit(jd) > .04 && open_(way(moon.az, moon.el))) { st.target = from + way(moon.az, moon.el) * 60000.f; st.zoom = .019f; return true; }
    float bells[3];
    if (yearshow::sounding("minster_bells", 0, bells)) { st.target = {bells[0], (std::max)(bells[1], 9000.f), bells[2]}; st.zoom = .16f; }
    else { st.target = from + V3{0, 6000, 60000}; st.zoom = .16f; }
    return true;
}
int scope_near(float x, float y, float z, V3* at) {        // y: not from the water under the pier
    float p[3], yaw;
    for (int i = 0; yearshow::scope(i, p, yaw); ++i)
        if (std::hypot(p[0] - x, p[2] - z) < 620 && std::fabs(p[1] - y) < 700) { *at = V3{p[0], p[1] + 640, p[2]} + V3{std::sin(yaw), 0, std::cos(yaw)} * -60.f; return i; }
    return -1;
}

// ------------------------------------------------------------------------------------------------ the museum
struct View { V3 eye, to; float high; };
const View kView[] = {{{640, 800, 640}, {-330, 400, -480}, .62f}, {{90, 720, 330}, {70, 340, -150}, .55f}, {{-560, 690, -60}, {-930, 580, -390}, .46f}, {{300, 800, -400}, {-20, 800, -960}, .66f}, {{390, 720, 330}, {700, 350, 300}, .45f}};
constexpr int kViews = 5;
std::atomic<bool> g_room{false};                           // it is a room of rooms.trr now
std::atomic<int> g_ask{-1};
std::atomic<float> g_lamb[3];
std::atomic<bool> g_gift{false}, g_talks{false};
V3 verity() { if (g_room) return {g_lamb[0], g_lamb[1], g_lamb[2]}; const auto p = yearshow::museum_place(); return of(p) + yearplace::face(p.yaw).turn({-330, 620, -640}); }
void talk() {
    const V3 v = verity();
    char key[8];
    const int had = carry() - 1;
    if (stage() == 0) { speak("lamb1", v, true); speak("lamb2", v, true, .6); stage() = 1; year::keep(); return; }
    if (stage() == 1) { speak("lamb3", v, true); speak("lara3", v, true, .5); speak("lamb4", v, true, .6); stage() = 2; year::keep(); return; }
    if (stage() == 2) {
        if (had < 0) { speak("lamb5", v, true); return; }
        speak("give", v, true); snprintf(key, sizeof key, "gave%d", had); speak(key, v, true, .8); speak("lamb6", v, true, .9);
        year::kept().brought = had; year::kept().brought_day = year::today();
        carry() = 0; stage() = 3; year::keep();
        machsnd::shot(machsnd::PAPER, .5f, .5f);
        return;
    }
    const int n = touched();
    if (n >= yearshow::kTags && !(once() & 1)) { once() |= 1; speak("lamb10", v, true); speak("lara10", v, true, .8); year::keep(); return; }
    if (n >= 5 && !(once() & 2)) { once() |= 2; speak("lamb9", v, true); year::keep(); return; }
    static int turn = 0;
    speak(turn++ % 2 ? "lamb8" : "lamb7", v, true);
}
void about(int view) {                                     // what is said of the thing she looks at
    const V3 v = verity();
    const auto air = year::now();
    switch (view) {
    case 1: speak(year::kept().brought < 0 ? "case_" : "case2", v, true, .5); break;
    case 2: speak("mugs", v, true, .5); break;
    case 3: speak("lady", v, true, .5); break;
    case 4: speak(air.rain > .04f ? "book_rain" : air.fog > .25f ? "book_fog" : air.snow > .04f || air.cover > .2f ? "book_snow" : air.warm > 25 ? "book_hot" : "book_dry", v, true, .5); break;
    default: break;
    }
}
void enter(Inside what) {
    st.in = what; st.since = st.look_at = st.now; st.view = 0; st.heard = 0;
    hush();
    if (what == ROOM_) { machsnd::shot(machsnd::DOOR_OPEN, .4f, .4f); if (stage() < 2 || carry() > 0) talk(); }
}
void leave() {
    if (st.in == ROOM_) { machsnd::shot(machsnd::DOOR_SHUT, .4f, .4f); if (!quiet() && st.next.size()) st.next.clear(); }
    st.in = OUT_;
    st.since = st.now;
}

// ------------------------------------------------------------------------------------------------ the man on the quay, 16 September
bool moon_night() { const float h = year::hour(); return year::today() == on(9, 16) && h > 18.9f && h < 22.f; }
void moon_talk(const Her& her, V3 him, float d) {
    auto& k = year::kept();
    static const char* const ask[3][3] = {{"moon1a", "moon1b", "moon1c"}, {"moon3a", "moon3b", "moon3c"}, {"moon5a", "moon5b", "moon5c"}};
    if (st.moon < 3 && k.words[2] >= 0) st.moon = 4;       // told already, on another evening like this one
    if (st.moon >= 3) {                                    // now he has it, and says it to whoever stands next to him
        if (d < 26 * M_ && quiet() && st.now - st.told_at > 19) {
            st.told_at = st.now;
            char key[8];
            snprintf(key, sizeof key, "told1%c", 'a' + (std::max)(0, k.words[0]) % 3); speak(key, him, false, .3, false, 14000);
            snprintf(key, sizeof key, "told2%c", 'a' + (std::max)(0, k.words[1]) % 3); speak(key, him, false, .5, false, 14000);
        }
        return;
    }
    if (d > 3.4f * M_) { if (st.moon > 0 && quiet()) st.moon = 0; return; }
    if (st.moon == 0 && st.moon_at < st.now - 24 && quiet()) { st.moon_at = st.now; speak("moon1", him); }
    if (!her.free) return;
    st.offer = MOON;
    if (!her.mine) return;                                 // she faces somebody or something else: the press is not for him
    static const wchar_t* const number[3] = {L"1", L"2", L"3"};
    for (int i = 0; i < 3; ++i) { const Row& r = kRow[row_of(ask[st.moon][i])]; hint(number[i], r.en, r.ko); }
    const int c = her.choice ? her.choice : her.action ? 1 : 0;
    if (!c || !st.next.empty()) return;
    hush();
    k.words[st.moon] = c - 1;
    speak(ask[st.moon][c - 1], {her.x, her.y + 640, her.z}, true, .1);
    if (st.moon == 0) { static const char* const back[3] = {"moon2a", "moon2b", "moon2c"}; speak(back[c - 1], him, false, .7); }
    else speak(st.moon == 1 ? "moon4" : "moon6", him, false, .8);
    if (++st.moon == 3) { st.told_at = st.now + 6; year::keep(); }
}

// ------------------------------------------------------------------------------------------------ what is only heard
void a_goal(const Her& her, bool ours) {                   // every house that has it on, each at its own distance; the town is late by a third of a second a hundred metres
    float w[72][3];
    const int n = yearshow::windows_near(her.x, her.z, 190 * M_, w, 72);
    int voices = 0;
    for (int i = 0; i < n; ++i) {
        const uint32_t k = uint32_t(w[i][0]) * 31u + uint32_t(w[i][2]) * 7u + uint32_t(st.now);
        const float d = std::hypot(w[i][0] - her.ears[0], w[i][2] - her.ears[2]);
        const double when = d / (343 * M_) + .15 + .55 * roll(k);
        const V3 at{w[i][0], w[i][1] + 700, w[i][2]};
        if (!ours) { if (i % 6 == 0) sound("shout", at, .35f, when + .5); if (i % 11 == 3) sound("door", at, .8f, when + 1.6); continue; }
        if (++voices > 40) break;
        sound(i % 5 == 4 ? "child_call" : "shout", at, .75f, when);
        if (i % 3 == 0) sound("shout", at, .7f, when + .7 + .8 * roll(k + 1));
        if (i % 4 == 1) sound("laugh", at, .8f, when + 2.2 + 2 * roll(k + 2));
        if (i % 9 == 5) sound("dog", at, .9f, when + 1.2 + 2 * roll(k + 3));
    }
    float p[3];
    for (int i = 0; yearshow::pubs(i, p); ++i) {
        const float d = std::hypot(p[0] - her.ears[0], p[2] - her.ears[2]);
        if (d > 420 * M_) continue;
        sound("roar", {p[0], p[1] + 500, p[2]}, ours ? .60f : .16f, d / (343 * M_) + .2);
        if (ours) for (int q = 0; q < 4; ++q) sound("shout", {p[0], p[1] + 500, p[2]}, 1, d / (343 * M_) + .3 + .4 * q);
    }
    if (ours) {                                            // and the whole town behind it, from every side, as one breath
        for (int i = 0; i < 6; ++i) { const float a = 1.05f * float(i), r = (420.f + 90.f * float(i)) * M_; sound("roar", {her.x + std::cos(a) * r, 1500, her.z + std::sin(a) * r}, .8f, r / (343 * M_) + .25); }
        for (int i = 0; i < 5; ++i) sound("horn_car", {her.x + 40000 * (roll(uint32_t(i) + 9) - .5f), 300, her.z + 40000 * (roll(uint32_t(i) + 19) - .5f)}, .8f, 3 + 2.3 * i);
    }
}
void nights(const Her& her) {
    const int day = year::today();
    const float h = year::hour(), was = st.day == day ? st.hour : h;
    if (st.day != day) { st.closed = st.morse = 0; if (day != on(9, 16)) st.moon = 0; }
    if (const auto* m = yearshow::match_on(day)) if (h > was && h - was < .1f)
        for (int i = 0; i < m->goals; ++i) if (was < m->goal[i].at && h >= m->goal[i].at) a_goal(her, m->goal[i].ours);
    st.day = day; st.hour = h;
    // The night of the eighth of November, after midnight: one set over the street, its window open.
    if (day == on(11, 9) && h > .74f && h < .90f) {
        float p[3];
        if (yearshow::sounding("closedown", 0, p)) {
            const V3 at{p[0], p[1], p[2]};
            const float d = std::hypot(p[0] - her.x, p[2] - her.z);
            if (st.closed == 0 && h < .80f && d < 70 * M_) { st.closed = 1; hush(); speak("close1", at, false, .4, true, 22000); speak("close2", at, false, .9, true, 22000); speak("close3", at, false, .9, true, 22000); }
            if (st.closed == 1 && h > .872f) { st.closed = 2; machsnd::shot(machsnd::TV_OFF, .2f, .2f); speak("close4", at, false, .8, true, 22000); }
        }
    }
    // The last quarter of an hour of 1997, on five hundred kilocycles.
    if (day == 364 && h > 23.885f) {
        const V3 at{338 * B, 700, 184 * B};
        if (st.morse < 4 && std::hypot(at.x - her.x, at.z - her.z) < 120 * M_ && quiet()) {
            static const char* const key[4] = {"morse1", "morse2", "morse3", "morse4"};
            sound("morse", at, 1.2f); sound("morse", at, 1.2f, 2.4);
            speak(key[st.morse++], at, false, .5, false, 40000);
        }
    }
}
}

Spot where(const char* what, int n) {
    Spot o;
    const auto set = [&](const yearshow::Place& p, float away) { for (int i = 0; i < 3; ++i) o.p[i] = p.p[i]; o.yaw = p.yaw; o.away = away; o.there = p.there; };
    if (!strcmp(what, "tag")) set(yearshow::tag_place(n), 480);
    if (!strcmp(what, "tuesday")) { set(yearshow::tuesday_place(n), 420); o.p[1] -= 430; }
    if (!strcmp(what, "museum")) set(yearshow::museum_place(), 1650);
    if (!strcmp(what, "man")) set(yearshow::moon_man(), 700);
    if (!strcmp(what, "scope")) { o.there = yearshow::scope(n, o.p, o.yaw); o.away = 420; }
    return o;
}
void say(const char* key) { speak(key, {0, 0, 0}, true); }
void step(const Her& her, double now) {
    st.last = st.now; st.now = now;
    st.hint.clear();
    st.offer = NOTHING;
    if (!yearshow::ready()) { quit(); return; }
    auto& kept = year::kept();
    for (size_t i = 0; i < st.due.size();) {
        if (st.due[i].when > now) { ++i; continue; }
        const float o[3] = {st.due[i].at.x, st.due[i].at.y, st.due[i].at.z};
        citysound::play(st.due[i].sound, o, st.due[i].gain);
        st.due[i] = st.due.back();
        st.due.pop_back();
    }
    // ---- one speaks after the other
    if (st.line.serial) { st.line.age = now - st.line_from; if (st.line.age > st.line.length + .5) { st.line = Line(); st.free_at = now; } }
    if (!st.line.serial && !st.next.empty() && now >= st.free_at + st.next.front().gap) {
        const Said s = st.next.front();
        st.next.pop_front();
        const Row& r = kRow[s.row];
        Line l;
        l.serial = ++st.serial; l.who = r.who; l.who_ko = r.who_ko; l.en = r.en; l.ko = r.ko; l.hz = r.hz; l.size = r.size; l.pace = r.pace;
        l.lara = !wcscmp(r.who, L"Lara");
        l.length = r.hz > 0 ? exchange::seconds_of({r.hz, r.size, r.pace, 1}, r.en) : .16 * double(wcslen(r.en));
        l.at[0] = s.at.x; l.at[1] = s.at.y; l.at[2] = s.at.z; l.reach = s.reach; l.close = s.close || l.lara; l.wall = s.wall;
        st.line = l;
        st.line_from = now;
    }
    nights(her);
    st.board = nullptr;
    if (st.in == OUT_) {
        const wchar_t* own = nullptr;
        if (const wchar_t* t = yearshow::board_near(her.x, her.y, her.z, &own)) { st.board = own; if (!own) for (const auto& b : kBoard) if (!wcscmp(b.en, t)) st.board = b.ko; }
    }
    const int day = year::today(), week = year::weekday(day);
    const float hour = year::hour();
    const V3 me{her.x, her.y, her.z};
    if (st.in == OUT_) {
        // ---- what is in reach
        float best = 640;
        for (int i = 0; i < yearshow::kTags; ++i) {
            const auto p = yearshow::tag_place(i);
            const float d = std::hypot(p.p[0] - me.x, p.p[2] - me.z);
            if (p.there && yearshow::tag_there(i, day) && d < best && std::fabs(p.p[1] - me.y) < 700) { best = d; st.offer = TAG_; st.offered = i; }
        }
        if (week == 1 && carry() == 0 && kept.brought < 0) for (int i = 0; i < yearshow::kTuesday; ++i) {
            const auto p = yearshow::tuesday_place(i);
            const float d = std::hypot(p.p[0] - me.x, p.p[2] - me.z);
            if (p.there && d < best && std::fabs(p.p[1] - me.y) < 700) { best = d; st.offer = TUESDAY; st.offered = i; }
        }
        V3 scope;
        if (scope_near(me.x, me.y, me.z, &scope) >= 0 && (st.offer == NOTHING || st.offered == yearshow::kTags - 1)) { st.offer = SCOPE; }
        if (const auto m = yearshow::museum_place(); m.there && !g_room) {
            const V3 q = V3{me.x - m.p[0], 0, me.z - m.p[2]}, out = yearplace::face(m.yaw).turn({0, 0, 1}), right = yearplace::face(m.yaw).turn({1, 0, 0});
            const float along = kit::dot(q, out), side = kit::dot(q, right);
            if (along > 900 && along < 2100 && std::fabs(side) < 620 && std::fabs(me.y - m.p[1]) < 500) st.offer = week >= 3 && hour >= 10 && hour < 16 ? MUSEUM : SHUT;
        }
        if (moon_night()) { const auto p = yearshow::moon_man(); if (p.there) moon_talk(her, of(p, 640), std::hypot(p.p[0] - me.x, p.p[2] - me.z)); }
        if (!her.free || now - st.since < .5) { if (st.offer != NOTHING) st.hint.clear(); st.offer = NOTHING; }
        if (st.offer != NOTHING) {
            const auto m = yearshow::museum_place();
            const V3 at = st.offer == TAG_ ? of(yearshow::tag_place(st.offered)) : st.offer == TUESDAY ? of(yearshow::tuesday_place(st.offered)) : st.offer == SCOPE ? scope : st.offer == MOON ? of(yearshow::moon_man()) : of(m);
            const float d = std::hypot(at.x - me.x, at.z - me.z);
            st.metres = d / M_;
            st.off = d < 60 ? 0.f : std::fabs(std::remainder(std::atan2(at.x - me.x, at.z - me.z) - her.yaw, 2 * kPi));
        }
        // The press is another's: no hint, and nothing begins. That a door is shut may still be read if nobody has it.
        const Offer has = her.mine || st.offer == SHUT ? st.offer : NOTHING;
        switch (has) {
        case TAG_: hint(L"E", L"There is a label on it", L"\uaf2c\ub9ac\ud45c\uac00 \ub2ec\ub824 \uc788\ub2e4"); break;
        case TUESDAY: hint(L"E", L"Somebody left this here. It is Tuesday", L"\ub204\uac00 \ub450\uace0 \uac14\ub2e4. \uc624\ub298\uc740 \ud654\uc694\uc77c"); break;
        case MUSEUM: hint(L"E", L"The Toll House Museum: mind the step", L"\ud1a8\ud558\uc6b0\uc2a4 \ubc15\ubb3c\uad00: \ubb38\ud131 \uc870\uc2ec"); break;
        case SHUT: hint(L"", L"Shut. Thursday to Sunday, ten till four", L"\ub2eb\ud798. \ubaa9\uc694\uc77c~\uc77c\uc694\uc77c, 10\uc2dc~4\uc2dc"); break;
        case SCOPE: hint(L"E", L"Look through it", L"\ub4e4\uc5ec\ub2e4\ubcf4\uae30"); break;
        default: break;
        }
        if (her.action) switch (has) {
        case TAG_: touch(st.offered); break;
        case TUESDAY:
            carry() = st.offered + 1;
            year::keep();
            sound(st.offered == 3 ? "hit_steel" : "hit_cloth", of(yearshow::tuesday_place(st.offered), 300), .15f);
            machsnd::shot(machsnd::PAPER, .4f, .4f);
            break;
        case MUSEUM: enter(ROOM_); break;
        case SCOPE: { const auto p = yearshow::tag_place(yearshow::kTags - 1); if (std::hypot(p.p[0] - me.x, p.p[2] - me.z) < 640) { kept.tags[0] |= 1u << (yearshow::kTags - 1); year::keep(); } aim(scope); st.scope = st.scope + kit::unit(st.target - st.scope) * 620.f; enter(EYEPIECE); speak("scope", scope, true, .4); break; }
        default: break;
        }
    } else {
        if (her.back || (st.in == ROOM_ && (hour >= 16.6f || hour < 9.3f))) { leave(); }
        else if (st.in == ROOM_) {
            const double t = now - st.since;
            if (t > .5) {
                if (her.side) { st.view = (st.view + her.side + kViews) % kViews; st.look_at = now; if (st.view && !(st.heard >> st.view & 1)) { st.heard |= 1 << st.view; hush(); about(st.view); } }
                if (her.action && st.next.empty() && (!st.line.serial || st.line.age > .6)) { hush(); if (st.view) about(st.view); else talk(); }
                if (st.view) hint(L"E", L"Ask about it", L"\ubb3c\uc5b4\ubcf4\uae30");
                else hint(L"E", stage() == 2 && carry() > 0 ? L"Give her the Tuesday" : L"Talk to her", stage() == 2 && carry() > 0 ? L"\ud654\uc694\uc77c\uc744 \uac74\ub124\uae30" : L"\ub9d0 \uac78\uae30");
                hint(L"\u2190 \u2192", L"Look round", L"\ub458\ub7ec\ubcf4\uae30");
            }
            hint(L"Esc", L"Go out", L"\ub098\uac00\uae30");
        } else hint(L"Esc", L"Step back", L"\ubb3c\ub7ec\uc11c\uae30");
        if (st.in == EYEPIECE && her.action && now - st.since > .6) leave();
    }
    if (const int ask = g_ask.exchange(-1); ask >= 0 && g_room) { hush(); if (ask) about(ask); else talk(); }
    g_gift = stage() == 2 && carry() > 0;
    g_talks = g_room && st.line.serial && !st.line.lara && st.line.close;
    // ---- what the street has to know
    st.told.touched = kept.tags[0];
    st.told.brought = kept.brought;
    st.told.taken = carry() - 1;
    for (int i = 0; i < 3; ++i) st.told.words[i] = kept.words[i];
    st.told.inside = st.in == ROOM_;
    st.told.scope = st.in == EYEPIECE && now - st.since > .15 ? st.zoom : 0.f;
    st.told.talking = st.in == ROOM_ && st.line.serial && !st.line.lara;
    yearshow::tell(st.told);
}
void quit() {
    st.in = OUT_;
    st.next.clear(); st.due.clear(); st.hint.clear();
    st.line = Line();
    st.offer = NOTHING;
    st.board = nullptr;
    st.tune_from = -99;
}
bool offered(float* off, float* metres, bool* face) {
    if (off) *off = st.off;
    if (metres) *metres = st.metres;
    if (face) *face = st.offer == MOON;
    return st.offer != NOTHING && st.offer != SHUT;
}
bool inside() { return st.in != OUT_; }
bool standing(float* at, float& yaw) {
    if (st.in != ROOM_) return false;
    const auto m = yearshow::museum_place();
    const V3 q = of(m, 34) + yearplace::face(m.yaw).turn({-300, 0, 330});
    at[0] = q.x; at[1] = q.y; at[2] = q.z;
    const V3 d = yearplace::face(m.yaw).turn({-30, 0, -970});
    yaw = std::atan2(d.x, d.z);
    return true;
}
void museum_room(bool there) { g_room = there; yearshow::museum_taken(there); }
void museum_ask(int what, const float at[3]) { for (int k = 0; k < 3; ++k) g_lamb[k] = at[k]; g_ask = what; }
bool museum_gift() { return g_gift; }
bool museum_talks() { return g_talks; }
const std::vector<Hint>& hints() { return st.hint; }
const Line& line() { return st.line; }
const wchar_t* reads() { return st.board; }
Tune tune() {
    Tune t;
    const double a = st.now - st.tune_from;
    if (a < 0 || a > 26) return t;
    t.id = 5; t.into = a; t.level = .5f * ease(float(a - 1.4) / 2.6f) * ease(float(26 - a) / 4);
    t.at[0] = st.tune_at.x; t.at[1] = st.tune_at.y; t.at[2] = st.tune_at.z;
    return t;
}
Look look() {
    Look l;
    if (st.in == ROOM_) {
        const auto m = yearshow::museum_place();
        const auto f = yearplace::face(m.yaw);
        const View& v = kView[st.view];
        const V3 e = of(m, 34) + f.turn(v.eye), t = of(m, 34) + f.turn(v.to);
        l.on = true; l.high = v.high;
        for (int i = 0; i < 3; ++i) { l.eye[i] = (&e.x)[i]; l.to[i] = (&t.x)[i]; }
    } else if (st.in == EYEPIECE) {
        l.on = true; l.high = st.zoom;
        // A breath of unrest: somebody's hand is on it.
        const float s = st.zoom * 60000 * .02f, a = float(st.now);
        const V3 t = st.target + V3{s * std::sin(a * .8f), s * .7f * std::sin(a * 1.13f), s * std::cos(a * .7f)};
        for (int i = 0; i < 3; ++i) { l.eye[i] = (&st.scope.x)[i]; l.to[i] = (&t.x)[i]; }
    }
    return l;
}
std::string story() {
    char t[260];
    snprintf(t, sizeof t, "offer %d %d, in %d view %d, tags %x (%d), carries %d, brought %d, talk %d, moon %d (%d %d %d), waiting %zu, sounds %zu", int(st.offer), st.offered, int(st.in), st.view, year::kept().tags[0], touched(),
        carry() - 1, year::kept().brought, stage(), st.moon, year::kept().words[0], year::kept().words[1], year::kept().words[2], st.next.size(), st.due.size());
    return t;
}
} }
