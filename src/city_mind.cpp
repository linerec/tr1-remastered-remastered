// What the people of Kingsmere need and feel. See city_mind.h.
//
// A day of somebody is folded once, when somebody asks: his diary gives the places and hours, those give the meals, the
// lavatories, the bed; between two such moments every gauge is a straight line. What is left to do for an answer is to
// find the line and lay the weather, the matters on his mind, the town's own day and the fading traces over it.
#include "city_mind_in.h"

#include <cstdio>
#include <cstring>
#include <cwchar>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "year_air.h"

namespace trmod { namespace minds {
namespace in {
Tables g;
Stats st;
#include "minds_words.inl"
constexpr int kMatters = int(sizeof kMatterSaid / sizeof *kMatterSaid), kSmalls = int(sizeof kSmall / sizeof *kSmall);
const wchar_t* why_said(uint32_t what, bool ko) { return what < kWhyKeys ? ko ? kWhySaid[what].ko : kWhySaid[what].en : L""; }

namespace {
using namespace trmod::traffic;                             // the kinds of places
constexpr float kRate = 20;                                 // minutes of the clock to one of walking

bool unpack(const uint8_t* from, size_t size, std::vector<uint8_t>& to) {
    using Create = BOOL(WINAPI*)(DWORD, void*, void**);
    using Open = BOOL(WINAPI*)(void*, const void*, size_t, void*, size_t, size_t*);
    using Close = BOOL(WINAPI*)(void*);
    const HMODULE dll = LoadLibraryExW(L"cabinet.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!dll) return false;
    const auto create = reinterpret_cast<Create>(reinterpret_cast<void*>(GetProcAddress(dll, "CreateDecompressor")));
    const auto run = reinterpret_cast<Open>(reinterpret_cast<void*>(GetProcAddress(dll, "Decompress")));
    const auto close = reinterpret_cast<Close>(reinterpret_cast<void*>(GetProcAddress(dll, "CloseDecompressor")));
    void* h = nullptr;
    size_t got = 0;
    if (!create || !run || !close || !create(5, nullptr, &h)) return false;
    const bool ok = run(h, from, size, to.data(), to.size(), &got) && got == to.size();
    close(h);
    return ok;
}
bool read(const std::wstring& path, void (*report)(const char*, ...)) {
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"rb") || !f) return false;
    char magic[4] = {};
    uint32_t h[8] = {};                                     // version, people, places, stages, ties, size, packed, check
    std::vector<uint8_t> packed;
    constexpr unsigned limit = 32u << 20; // JOY net
    bool ok = fread(magic, 4, 1, f) == 1 && fread(h, sizeof h, 1, f) == 1 && !std::memcmp(magic, "KMM1", 4) && h[0] == 3 &&
              h[1] && h[1] < 0xFFFF && h[2] < 0xFFFF && h[3] < 1u << 22 && h[4] < 1u << 22 && h[6] < limit &&
              uint64_t(h[5]) == uint64_t(h[1]) * sizeof(Person) + uint64_t(h[3]) * sizeof(Stage) + uint64_t(h[4]) * sizeof(Tie) + h[2];
    if (ok) {
        packed.resize(h[6]);
        g.raw.assign(h[5], 0);
        ok = fread(packed.data(), 1, packed.size(), f) == packed.size() && unpack(packed.data(), packed.size(), g.raw);
    }
    if (!ok && report) report("minds.dat refused (packed %u bytes, limit %u bytes)", h[6], limit);
    fclose(f);
    if (!ok) { g.raw.clear(); return false; }
    const uint8_t* p = g.raw.data();
    g.n = h[1]; g.places = h[2]; g.nstage = h[3]; g.ntie = h[4];
    g.person = reinterpret_cast<const Person*>(p); p += size_t(g.n) * sizeof(Person);
    g.stage = reinterpret_cast<const Stage*>(p); p += size_t(g.nstage) * sizeof(Stage);
    g.tie = reinterpret_cast<const Tie*>(p); p += size_t(g.ntie) * sizeof(Tie);
    g.trade = p;
    for (uint32_t i = 0; i < g.n; ++i)
        ok = ok && uint64_t(g.person[i].stage) + g.person[i].stages <= g.nstage && uint64_t(g.person[i].tie) + g.person[i].ties <= g.ntie;
    for (uint32_t i = 0; i < g.nstage; ++i) ok = ok && (g.stage[i].key & 0x7FFF) < kMatters;
    for (uint32_t i = 0; i < g.ntie; ++i) ok = ok && g.tie[i].who < g.n;
    return ok;
}

// ---- the weather, asked for once a minute however many ask
struct Sky { int minute = -(1 << 30); year::Air air; float dark = 0; };
const Sky& sky(double minute) {
    static Sky kept[41];                                    // so many that the hours find_boil() asks for do not take each other's place
    static int lit = -1;
    static year::Sun sun;
    const int m = int(std::floor(minute));
    Sky& k = kept[uint32_t(m) % 41];
    if (k.minute == m) return k;
    const int day = int(std::floor(m / 1440.)), doy = citizens::day_of_year(day);
    const float hour = float(m - day * 1440) / 60;
    if (lit != doy) { sun = year::sun_hours(doy); lit = doy; }
    k.minute = m;
    k.air = year::air(doy, hour);
    k.dark = 1 - smooth((hour - sun.rise + .5f) / .8f) * smooth((sun.set + .6f - hour) / .8f);
    return k;
}
// What a whole day was like, for sleep and for tempers.
struct DayAir { int doy = -1; bool hot = false, gale = false, thunder = false, wet = false, frost = false, sunny = false; int grey = 0; };
const DayAir& day_air(int doy) {
    static DayAir kept[8];
    doy = (doy % 365 + 365) % 365;
    DayAir& k = kept[doy % 8];
    if (k.doy == doy) return k;
    const auto w = year::word_of(doy);
    k.doy = doy;
    k.hot = w.warm >= 8; k.gale = w.wind >= 7; k.thunder = w.sky == 't' || w.sky == 'h'; k.frost = w.warm <= 2 || w.mark == 'x';
    k.wet = w.sky == 'r' || w.sky == 'R' || w.sky == 'm' || w.sky == 'e';
    k.sunny = (w.sky == 'c' || w.sky == 'f') && w.warm >= 4;
    k.grey = 0;
    for (int i = 0; i < 6; ++i) { const char s = year::word_of(((doy - i) % 365 + 365) % 365).sky; k.grey += s == 'r' || s == 'R' || s == 'd' || s == 'o'; }
    return k;
}

// ---- days the whole town feels: day of the year, hour, why, who (0 everybody), joy, sorrow, anger, hours it lasts
struct Town { int16_t doy; float hour; uint8_t why; uint32_t who; int8_t joy, sorrow, anger; float lasts; };
constexpr Town kTown[] = {
    {0, 0, Y_feast, 0, 14, 0, 0, 14}, {87, 8, Y_feast, 0, 6, 0, 0, 20}, {88, 9, Y_feast, 0, 10, 0, 0, 14},
    {105, 21.6f, Y_won, Rovers, 44, 0, 0, 20}, {105, 21.6f, Y_won, 0, 10, 0, 0, 12}, {120, 7, Y_polling, 0, 0, 0, 6, 15},
    {122, 16.8f, Y_won, Rovers, 52, 0, 0, 40}, {122, 16.8f, Y_won, 0, 12, 0, 0, 20}, {124, 10, Y_feast, 0, 6, 0, 0, 9},
    {130, 16.8f, Y_won, Rovers, 26, 0, 0, 16}, {136, 16.7f, Y_won, Rovers, 60, 0, 0, 48}, {136, 16.7f, Y_won, 0, 26, 0, 0, 30},
    {200, 11, Y_feast, 0, 9, 0, 0, 10}, {203, 15.4f, Y_feast, AtSchool_, 46, 0, 0, 60}, {242, 7, Y_hush, 0, -14, 34, 0, 150},
    {248, 9, Y_hush, 0, 0, 22, 0, 40}, {260, 21.5f, Y_won, Rovers, 40, 0, 0, 20}, {283, 20.9f, Y_won, 0, 22, 0, 0, 22},
    {286, 16.8f, Y_lost, Rovers, -10, 18, 20, 30}, {303, 17.5f, Y_feast, AtSchool_, 34, 0, 0, 8}, {308, 18, Y_feast, 0, 14, 0, 0, 8},
    {312, 10.5f, Y_hush, 0, 0, 14, 0, 6}, {325, 17, Y_feast, 0, 16, 0, 0, 8}, {357, 15, Y_feast, 0, 14, 0, 0, 16},
    {358, 6, Y_feast, AtSchool_, 40, 0, 0, 12}, {358, 9, Y_feast, 0, 20, 0, 0, 14}, {359, 16.7f, Y_won, Rovers, 48, 0, 0, 40},
    {364, 19, Y_feast, 0, 20, 0, 0, 10}};
// The ordinary Saturdays of the Rovers: 1 won, -1 lost, 0 drawn or not playing. They are not a good side.
int saturday(int doy) {
    if (almanac::date(doy).weekday != 5 || (doy > 130 && doy < 220) || doy == 122 || doy == 136 || doy == 248) return 0;
    const float r = share(uint32_t(doy), 0x20u);
    return r < (doy > 220 && doy < 320 ? .2f : .36f) ? 1 : r < .72f ? -1 : 0;
}

// ---- nights
struct Look { float first = 28, home = 4, last = 4, pub = 0; uint8_t why = 0; int n = 0; };
// Of a day only what the night before and after wants to know.
Look glance(uint32_t c, const Person& p, int day) {
    walkers::Line l[24];
    Look o;
    o.n = lines(c, day, l, 24);
    if (o.n > 1) { o.first = l[1].from; o.why = l[1].purpose; }
    for (int i = 1; i < o.n; ++i) {
        const float at = arrival(p, c, l, i), until = i + 1 < o.n ? l[i + 1].from : 28.f;
        if (l[i].purpose == walkers::ToHome) o.home = at;
        else if (l[i].purpose == walkers::ToPub && at > 17 && p.flags & Drinker) o.pub += (std::max)(0.f, until - at);
        o.last = at;
    }
    if (o.n > 1 && l[o.n - 1].purpose != walkers::ToHome) o.home = 28;
    return o;
}
struct Night { float bed, wake, lost; uint8_t why; };       // bed: hour of the day before (4..29), wake of this one; lost: hours lain awake
constexpr uint8_t kMatterItself = 0xFF;
float wakes(uint32_t c, const Person& p, int day, const Look& to) {
    // His book has the hour (needs.py); from one Tuesday to the next it is a little different, but he is never late for it.
    const float h = float(g.world.book->life(c, citizens::day_plan(day)).wake) / 60 + .4f * (share(c, 0x5200u + uint32_t(day)) - .5f);
    return (std::max)(4.f, (std::min)(h, to.first - (p.age < 13 ? .35f : .5f)));
}
float worry(uint32_t c, const Person& p, int day);
Night night(uint32_t c, const Person& p, int day, const Look& before, const Look& to) {
    Night o;
    const int doy = citizens::day_of_year(day - 1);
    const citizens::DayLife last = g.world.book->life(c, citizens::day_plan(day - 1)), now = g.world.book->life(c, citizens::day_plan(day));
    const bool shift = before.home > 27.4f, by_day = now.sleep < now.wake;  // he comes home when others get up; he sleeps while they work
    const float bed = (last.sleep < last.wake ? 23.4f : float(last.sleep) / 60) + .4f * (share(c, 0x5500u + uint32_t(day)) - .5f);
    o.wake = wakes(c, p, day, to);
    if (shift && by_day) o.bed = 24 + float(now.sleep) / 60;
    else {
        o.bed = (std::max)(bed, (std::min)(before.home, 28.6f) + (shift ? .8f : .4f));
        if (shift) o.wake = (std::max)(o.wake, (std::min)(o.bed - 24 + 7.f, to.first - .7f));
        else if (by_day) o.wake = (std::min)(9.3f, to.first - .7f);         // the shift begins tonight: he lies in
    }
    if (o.wake + 24 - o.bed < 2) o.wake = o.bed - 22;
    // What keeps him awake, and most of all what.
    float most = 0;
    o.lost = 0;
    o.why = Y_night;
    const auto lose = [&](float hours, uint8_t why) { o.lost += hours; if (hours > most) { most = hours; o.why = why; } };
    const float w = worry(c, p, day - 1);
    lose(2.2f * smooth((w - 24) / 70) * (.6f + .008f * p.wor), kMatterItself);
    if (p.flags & Nerves) lose(.55f, Y_night);
    if (p.flags & HasBaby) lose(p.flags & Woman ? 1.9f : 1.1f, Y_baby);
    else if (p.flags & HasSmall) lose(.25f + (share(c, 0x5600u + uint32_t(day)) < .2f ? .8f : 0.f), Y_baby);
    const DayAir a = day_air(doy);
    if (p.flags & (BadBack | Chest | Ulcer) || p.age > 72 || p.limits & (citizens::Expecting | citizens::Knees)) lose(.35f + (a.wet || a.frost ? .35f : 0.f) + (p.age > 72 ? .15f : 0.f), Y_ache);
    if (a.hot) lose(.6f, Y_heat);
    if (a.gale) lose(.55f, Y_gale);
    if (a.thunder && share(c, 0x57) < .6f) lose(.45f, Y_night);
    if (before.pub > 2.1f) lose(.35f * (std::min)(before.pub, 4.f), Y_hangover);
    if (shift) lose(1.f, Y_shift);
    const float odd = share(c, 0x5800u + uint32_t(day));                    // a bad night now and then, for nothing at all
    lose(odd < .06f ? 1.7f : .5f * odd, Y_night);
    o.lost = (std::min)(o.lost, (o.wake + 24 - o.bed) * .7f);
    return o;
}
float needs_sleep(const Person& p) { return p.age > 64 ? 6.7f : p.age > 17 ? 7.3f : p.age > 12 ? 8.6f : 9.8f; }
// How rested one gets up after these three nights, the last one first.
float at_waking(const Person& p, const Night* n) {
    float debt = 0, k = 1;
    for (int i = 0; i < 3; ++i, k *= .5f) debt += k * clamp(needs_sleep(p) - (n[i].wake + 24 - n[i].bed - n[i].lost), -1.5f, 5.f);
    return clamp(6 + 8.5f * debt, 3.f, 66.f);
}
constexpr float kEase = 9;                                  // of tiredness, an hour of sleep, as the last hours of the night go

// ---- what is on his mind
struct Press { float p = 0, bright = 0, dull = 0, cross = 0, dread = 0, shame = 0, money = 0, top = 0; uint16_t key = 0; uint8_t mood = 0, which = 0, many = 0; };
bool of_money(uint16_t key) {
    static const uint8_t list[] = {6, 7, 16, 19, 20, 33, 34};               // lease, takings, arrears, loan, tick, pension, fees
    for (uint8_t k : list) if (k == key) return true;
    static const wchar_t* const words[] = {L"money", L"betting", L"horses", L"second job", L"father forgets", L"rent", L"friend and"};
    for (const wchar_t* w : words) if (std::wcsstr(kMatterSaid[key].en, w)) return true;
    return false;
}
// doy may be a fraction: the hours before a date weigh.
Press press(uint32_t c, const Person& p, float doy, int day) {
    static const float kToday[] = {112, 72};                 // anger, sorrow, for a matter of full weight
    static const float kHeavy[] = {.42f, .5f, .8f, 1.f, 1.f, 1.15f};
    static uint8_t money[kMatters];                         // 1 no, 2 yes
    const Stage* s = nullptr;
    const int n = stages(c, &s);
    Press o;
    float free_ = 1;
    int last = -1;
    for (int i = n - 1; i >= 0; --i) {                      // of every matter the stage it is at: the last that has begun
        const int which = s[i].mood >> 4;
        if (which == last || float(s[i].day) > doy) continue;
        last = which;
        ++o.many;
        const uint8_t mood = uint8_t((std::min)(s[i].mood & 15, 5));
        const Outcome how = outcome_by(c, uint32_t(which), day);            // what became of it, by Lara's doing or not doing
        const float since = doy - float(s[i].day), left = s[i].due == 0xFFFF ? 1e3f : float(s[i].due) - doy;
        const float turn_ = s[i].day ? std::exp(-since / 9) : 0.f;          // it has just turned: that is felt for a week or two
        const float near_ = left < 60 ? std::exp(-(std::max)(left, 0.f) / 10) : 0.f;
        const float w = float(s[i].weight) * .01f, k = w * (.55f + .009f * p.wor);
        float v = k * kHeavy[mood] * (.20f + .30f * turn_ + .72f * near_) * (s[i].key >> 15 ? 1.15f : 1.f);
        if (mood == SCheerful) v *= .45f;
        if (how == Helped) { v *= .33f; o.bright += 12 * w; } else if (how == NotHelped) { v *= 1.2f; o.dull += 9 * w; } else if (how == Harmed) { v *= 1.35f; o.cross += 14 * w; }
        v = clamp(v, 0.f, .97f);
        free_ *= 1 - v;
        const float f = w * (.35f + .65f * turn_);
        const float today = s[i].day && int(s[i].day) == int(doy) ? w * (1.15f - .3f * float(o.many > 1)) : 0.f;
        if (mood == SCheerful) o.bright += 26 * f;
        if (mood == SAngry) o.cross += kToday[0] * today;
        if (mood == STired || mood == SScared) o.dull += kToday[1] * today;
        if (mood == SScared || mood == SWary) o.cross += .5f * kToday[0] * today;
        if (mood == STired) o.dull += 30 * f + 14 * w * near_;
        if (mood == SAngry) o.cross += 30 * f + 14 * w * near_;
        if (mood == SScared) o.dread += 34 * f + 20 * w * near_;
        if (mood == SWary) o.dread += 12 * w * (.4f + near_);
        const uint16_t key = s[i].key & 0x7FFF;
        if (!money[key]) money[key] = uint8_t(of_money(key) ? 2 : 1);
        if (money[key] == 2) o.money += 22 * w * (.5f + near_);
        if (key == 20 || key == 16 || key == 40) o.shame += 26 * w;         // tick, arrears, broke_it
        const float loud = v + .25f * f;
        if (loud > o.top) { o.top = loud; o.key = key; o.mood = mood; o.which = uint8_t(which); }
    }
    o.p = 100 * (1 - free_);
    return o;
}
float worry(uint32_t c, const Person& p, int day) { return press(c, p, float(citizens::day_of_year(day)) + .8f, day).p; }

// ---- a day folded
uint32_t traits_of(const Person& p) {                       // the bits of minds_words.py WHO
    const int back = p.strain & 3, smile = p.strain >> 2 & 3, clock = p.strain >> 4 & 3;
    uint32_t b = 1u | (smile > 1 ? 2u : 0u) | (back > 1 ? 4u : 0u) | (clock > 1 ? 8u : 0u);
    const auto has = [&](uint32_t f, int at) { if (p.flags & f) b |= 1u << at; };
    has(HasKids, 4); has(HasSmall, 5); has(HasDog, 6); has(Gardens, 7); has(Drinker, 8); has(Rovers, 9); has(Alone, 10); has(Widowed, 11); has(NightShift, 12);
    if (p.age > 64) b |= 1u << 13;
    if (p.age > 4 && p.age < 12) b |= 1u << 14;
    has(Teen, 15);
    b |= 1u << (p.flags & Woman ? 16 : 17);
    has(Bets, 18); has(Reads, 19); has(Plays, 20); has(HasCar, 21);
    return b;
}
void small_thing(uint32_t c, const Person& p, int day, Digest& d) {
    const uint32_t s = dice(c, 0x7000u + uint32_t(day));
    if (p.age < 4 || (s & 255) > 175) return;               // two days in three something sticks
    // Where he goes that day, and when: the first time, or for the house one of the evening's as well.
    float at[5] = {-1, -1, -1, -1, -1};
    for (int k = 0; k < d.n; ++k) {
        const uint8_t w = d.seg[k].at;
        const int i = w == AtWork ? 0 : w == InSchool ? 1 : w == AtHome ? 2 : w == AtShop ? 3 : w == Outside || w == OnWay ? 4 : -1;
        if (i < 0 || (at[i] >= 0 && !(i == 2 && at[i] < 15 && s >> 28 & 1))) continue;
        const float to = k + 1 < d.n ? d.seg[k + 1].from : 28.f;
        at[i] = d.seg[k].from + (to - d.seg[k].from) * float(s >> 16 & 255) / 256;
    }
    const uint32_t who = traits_of(p);
    const auto fits = [&](const Small& q) { return q.who & who && at[q.where] >= 0 && !(p.age < 16 && q.who == 1 && q.where != 4); };
    // His own kind of day first: what happens to anybody only half as often.
    int count = 0, own = 0;
    for (int i = 0; i < kSmalls; ++i) if (fits(kSmall[i])) { ++count; own += kSmall[i].who != 1; }
    const bool mine = own > 3 && (s >> 24 & 15) < 9;
    int want = int((s >> 8 & 255) * uint32_t(mine ? own : count) >> 8);
    for (int i = 0; i < kSmalls; ++i) {
        if (!fits(kSmall[i]) || (mine && kSmall[i].who == 1) || want--) continue;
        d.thing = uint8_t(i);
        d.thing_at = at[kSmall[i].where];
        return;
    }
}

struct Span_ { float from; uint8_t at, with; uint16_t place; };
bool has_loo(uint8_t at) { return at == AtHome || at == AtWork || at == InSchool || at == AtPub || at == AtCafe || at == AtVisit; }

void fold(uint32_t c, const Person& p, int day, Digest& d) {
    d.who = c;
    d.day = day;
    d.n = 0;
    walkers::Line l[24];
    const int n = lines(c, day, l, 24);
    const int doy = citizens::day_of_year(day), plan = citizens::day_plan(day);
    const bool weekday = plan < 5 || plan == 7;
    Look look[5];                                           // the day three before .. the day after
    for (int i = 0; i < 5; ++i) look[i] = glance(c, p, day - 3 + i);
    Night nights[4];                                        // into tomorrow, today, yesterday, the day before
    for (int i = 0; i < 4; ++i) nights[i] = night(c, p, day + 1 - i, look[3 - i], look[4 - i]);
    const float fresh = at_waking(p, nights + 1), next = at_waking(p, nights);
    const Night& was = nights[1];
    d.wake = (std::max)(was.wake, 4.f);
    d.bed = (std::min)(nights[0].bed, 28.f);
    d.lost = was.lost;
    d.slept = was.wake + 24 - was.bed - was.lost;
    d.why_night = was.why;
    const Press q = press(c, p, float(doy) + .45f, day);
    d.pressure = q.p; d.key = q.key; d.stage_mood = q.mood; d.which = q.which; d.many = q.many;
    d.bright = q.bright; d.dull = q.dull; d.cross = q.cross; d.dread = q.dread; d.shame = q.shame;
    {   // The purse: what one is worth, and how long until Friday, or until the end of the month.
        static const float poor[] = {62, 46, 24, 11, 4};
        const auto date = almanac::date(doy);
        const citizens::Body b = g.world.book->body(c);
        const int week = ((int(b.payday) - date.weekday) % 7 + 7) % 7;
        // How long until there is money again, 0 today .. 1 it was yesterday.
        const float wait = b.pay == citizens::Monthly ? float(((int(b.payday) - date.day) % 30 + 30) % 30) / 29
            : b.pay == citizens::Fortnight ? float(week + ((day + week) / 7 + int(dice(c, 0x65) & 1) & 1) * 7) / 13 : float(week) / 6;
        static const float swing[] = {0, 18, 18, 20, 12, 18};               // NoPay, Weekly, Monthly, Fortnight, Pension, Pocket
        d.money = poor[(std::min)(int(p.purse), 4)] + swing[(std::min)(int(b.pay), 5)] * (1 - wait) * (p.purse < 3 ? 1.f : .4f) + q.money + (doy > 330 && doy < 358 ? 7.f : 0.f);
        if (b.pay && wait == 0) d.money *= .6f;
        if (p.age < 16) d.money *= .25f;
    }

    // ---- where he is
    Span_ span[56];                                         // of 24 lines each a way and a stay, and the night at both ends
    int m = 0;
    const auto put = [&](float from, uint8_t at, uint16_t place, bool with) {
        from = clamp(from, 4.f, 28.f);
        while (m && span[m - 1].from >= from - .004f) --m;
        if (m && span[m - 1].at == at && span[m - 1].place == place && span[m - 1].with == uint8_t(with)) return;
        if (m < 56) span[m++] = {from, at, uint8_t(with), place};
    };
    const uint16_t home = n ? l[0].place : uint16_t(0);
    if (was.bed > 28.02f) put(4, AtHome, home, false);
    if (d.wake > 4.02f) put((std::max)(4.f, was.bed - 24), Asleep, home, false);
    put(d.wake, AtHome, home, false);
    for (int i = 1; i < n; ++i) {
        const float at = arrival(p, c, l, i), until = i + 1 < n ? l[i + 1].from : 28.f;
        const int kind = l[i].place < g.world.net->places.n ? g.world.net->places[l[i].place].kind : int(Home);
        const bool with = l[i].lead >= 0 || l[i].many > 0;
        if (l[i].from >= d.bed) break;
        if (l[i].place != l[i - 1].place) put(l[i].from, OnWay, l[i].place, with);
        if (at >= until) continue;
        uint8_t a = Outside;
        switch (l[i].purpose) {
        case walkers::AtHome: case walkers::ToHome: a = l[i].place == home ? AtHome : AtVisit; break;
        case walkers::ToWork: a = AtWork; break;
        case walkers::ToSchool: a = InSchool; break;
        case walkers::ToPub: a = AtPub; break;
        case walkers::ToLunch: a = kind == Pub ? AtPub : kind == Cafe || kind == Office ? AtCafe : kind == Shop ? AtShop : Outside; break;
        default: a = l[i].inside ? AtVisit : kind == Cafe ? AtCafe : kind == Pub ? AtPub : kind == Shop ? AtShop : kind <= Hall ? AtVisit : Outside;
        }
        put(at, a, l[i].place, with);
    }
    if (d.bed < 27.98f) put(d.bed, Asleep, home, false);

    // ---- when he eats
    struct Meal { float at, size; } meal[10];
    int meals = 0;
    float last = d.wake - 11;
    const auto eat = [&](float at, float size) {
        if (meals < 10 && (!meals || at >= meal[meals - 1].at)) meal[meals++] = {at, size};
        if (size > .6f) last = at;
    };
    d.hungry = 0;
    const citizens::DayLife eats = g.world.book->life(c, plan);             // his hours for it; what the day does to them follows below
    const auto hour_of = [](int minute, float other) { return minute < 0 ? other : float(minute) / 60; };
    const float dinner = hour_of(eats.dinner, 12.15f + .9f * share(c, 0x61)), supper = hour_of(eats.tea, 17.1f + 1.5f * share(c, 0x62));
    bool breakfast = false;
    for (int i = 0; i < m; ++i) {
        const float a = span[i].from, b = i + 1 < m ? span[i + 1].from : 28.f;
        const uint32_t s = uint32_t(day) * 8 + uint32_t(i);
        bool lunch = false;
        for (int k = 1; k < n && !lunch; ++k) lunch = l[k].purpose == walkers::ToLunch && l[k].place == span[i].place && std::fabs(arrival(p, c, l, k) - a) < .02f;
        if (lunch) { eat(a + (std::min)(.2f, (b - a) * .3f), .92f); breakfast = true; continue; }
        switch (span[i].at) {
        case AtHome: {
            if (!breakfast && a >= d.wake - .01f) {
                breakfast = true;
                const bool hurry = b - a < .62f;
                if (p.age > 11 && (eats.breakfast < 0 || share(c, 0x600u + s) < (hurry ? .22f : .02f) + .0015f * d.pressure)) { d.hungry = 1; last = (std::max)(last, a - 1); }
                else eat(a + (std::min)((std::max)(hour_of(eats.breakfast, 0) - d.wake, .15f), (b - a) * .6f), hurry ? .66f : .85f);
            }
            for (int k = 0; k < 4; ++k) {
                float t = (std::max)(a + .35f, last + 4.1f);
                // At the hours at which one eats; but whoever comes home famished does not wait for them.
                if (a - last > 5.4f) t = a + (std::min)(.35f, (b - a) * .4f);
                else if (t > 9.5f && t < dinner) t = dinner; else if (t > 13.9f && t < supper) t = supper;
                if (t > b - .05f || t > d.bed - .6f) break;
                eat(t, .94f);
            }
            break;
        }
        case AtWork: {
            const float t = dinner > a + .2f && dinner < b - .2f && last < dinner - 2.8f ? dinner : (std::max)(last + 5.2f, a + .3f);
            bool soon = false;                              // he goes out for it
            for (int k = 1; k < n; ++k) soon = soon || (l[k].purpose == walkers::ToLunch && std::fabs(l[k].from - t) < 1.6f);
            if (p.flags & TeaDrinker && a < 10.1f && b > 11) eat(10.2f + .7f * share(c, 0x64), .22f);
            if (soon || t > b) break;
            if (share(c, 0x6500u + s) < .07f + .0035f * d.pressure) { d.hungry = 2; break; }
            eat(t, .86f);
            if (t + 5.2f < b) eat(t + 5.2f, .7f);
            break;
        }
        case InSchool: if (a < 12.2f && b > 12.8f) eat(12.2f + .3f * share(c, 0x66), .85f); break;
        case AtCafe: eat(a + (std::min)(.15f, (b - a) * .4f), last + 4 < a ? .85f : .35f); break;
        case AtPub: if (b - a > .4f) eat(a + .35f, last + 4.8f < a ? .82f : .22f); break;
        case AtVisit: if (b - a > .6f) eat(a + .4f, last + 5 < a ? .85f : .25f); break;
        case AtShop: { const int t = trade(span[i].place); if (t >= 2 && t <= 7 && last + 2.6f < a) eat(a + (std::min)(.08f, (b - a) * .5f), last + 4 < a ? .8f : .4f); break; }
        default: break;
        }
    }
    d.last_meal = last;

    // ---- the lines
    const float talk = .5f + .011f * p.tal, back = float(p.strain & 3), smile = float(p.strain >> 2 & 3), clock = float((std::max)(p.strain >> 4 & 3, p.strain >> 6 & 3));
    const bool alone = (p.flags & Alone) != 0;
    float v[Chans];
    v[CFood] = 36; v[CRest] = fresh + (d.wake - 4) * kEase; v[CToilet] = 30; v[CCompany] = 16 + (alone ? 22 : 0) * talk + (p.flags & Widowed ? 8 : 0);
    v[CFun] = 26 - .12f * float(p.hum - 50); v[CLegs] = 0; v[CLoad] = 0; v[CDrink] = 0;
    if (was.bed > 28.02f) v[CRest] = 82;
    for (int k = 0; k < Chans; ++k) v[k] = clamp(v[k], 0.f, kCap[k]);
    float t = 4;
    int i = 0, e = 0;
    while (t < 27.999f && d.n < kSegs) {
        while (i + 1 < m && span[i + 1].from <= t + 1e-4f) ++i;
        const Span_& w = span[i];
        float to = i + 1 < m ? span[i + 1].from : 28.f;
        while (e < meals && meal[e].at < t + 1e-4f) {
            v[CFood] = v[CFood] * (1 - meal[e].size) + 2 * meal[e].size;
            if (meal[e].size > .3f) v[CToilet] = (std::min)(v[CToilet] + 6, 100.f);
            ++e;
        }
        if (e < meals && meal[e].at < to) to = meal[e].at;
        // At home by day the others are out: until five he has the house to himself.
        const bool empty = w.at == AtHome && (alone || (weekday && t >= 8.5f && t < 16.5f));
        if (w.at == AtHome && weekday && !alone) { if (t < 8.499f && to > 8.5f) to = 8.5f; else if (t >= 8.5f && t < 16.499f && to > 16.5f) to = 16.5f; }
        Seg& o = d.seg[d.n++];
        o = Seg();
        o.from = t;
        o.at = w.at; o.with = w.with; o.place = w.place;
        float* s = o.s;
        const bool asleep = w.at == Asleep, night_ = asleep && t > 14;
        s[CFood] = asleep ? 2.2f : 9.f * (p.age < 20 && p.age > 9 ? 1.25f : p.age > 64 ? .82f : 1.f) * (w.at == AtWork ? 1 + .08f * back : 1.f);
        s[CRest] = 3.7f + (w.at == AtWork ? .5f * back + .15f * smile : w.at == AtHome || w.at == AtPub || w.at == AtCafe ? -.6f : w.at == OnWay ? .8f : 0.f) + (p.age > 72 ? .5f : 0.f);
        if (night_) s[CRest] = ((std::min)(next + (std::max)(nights[0].wake - 4, 0.f) * kEase, kCap[CRest]) - v[CRest]) / (28 - t);     // four o'clock finds him where tomorrow begins
        else if (asleep) s[CRest] = (fresh - v[CRest]) / (std::max)(d.wake - t, .05f);
        s[CToilet] = asleep ? 4.f : 11.f + (p.age > 64 ? 3.f : 0.f) + (p.limits & citizens::Expecting ? 6.f : 0.f) + (p.flags & TeaDrinker ? 2.f : 0.f) + (w.at == AtPub ? 12.f : 0.f) + (p.age < 8 ? 3.f : 0.f);
        switch (w.at) {
        case Asleep: s[CCompany] = -1; s[CFun] = -3; s[CLegs] = -20; s[CLoad] = -9; break;
        case AtHome: s[CCompany] = w.with ? -9.f : empty ? 5.2f * talk : -7.f; s[CFun] = t > 16 ? -5.f : empty ? 2.5f : -1.f; s[CLegs] = -12;
            s[CLoad] = p.flags & (HasSmall | HasBaby) && p.flags & Woman ? 2.f : -10.f; break;
        case AtWork: s[CCompany] = smile > 1 ? -5.f : clock > 2 ? 3.5f * talk : -3.f; s[CFun] = 2.f + 2.2f * clock; s[CLegs] = 1.2f + 2.4f * back;
            s[CLoad] = 2.2f + 1.3f * smile + .7f * clock; break;
        case InSchool: s[CCompany] = -7; s[CFun] = 5.5f; s[CLegs] = 0; s[CLoad] = 3; break;
        case AtShop: s[CCompany] = -6; s[CFun] = p.flags & Woman ? -1.f : 3.f; s[CLegs] = 4; s[CLoad] = 0; break;
        case AtPub: s[CCompany] = -24; s[CFun] = -18; s[CLegs] = -16; s[CLoad] = -18; break;
        case AtCafe: s[CCompany] = w.with ? -22.f : -5.f; s[CFun] = -9; s[CLegs] = -22; s[CLoad] = -14; break;
        case AtVisit: s[CCompany] = -20; s[CFun] = -9; s[CLegs] = -10; s[CLoad] = -9; break;
        case Outside: s[CCompany] = w.with ? -18.f : 2.f * talk; s[CFun] = -8; s[CLegs] = 0; s[CLoad] = -9; break;
        default: s[CCompany] = w.with ? -16.f : 1.5f * talk; s[CFun] = 0; s[CLegs] = 5; s[CLoad] = -3; break;
        }
        s[CDrink] = w.at == AtPub && p.age > 17 ? (p.flags & Drinker ? 17.f : 4.f) : -8.f;
        // The lavatory: when it is time and there is one, and once on getting up.
        if (has_loo(w.at)) {
            const float hold = p.age < 8 ? 34.f : p.age > 64 ? 38.f : 50.f;
            if ((d.n > 1 && d.seg[d.n - 2].at == Asleep) || v[CToilet] > hold) v[CToilet] = 3;
            // Before he goes out he goes, to be on the safe side; most do.
            if (w.at != Asleep && i + 1 < m && span[i + 1].at == OnWay && t > to - .3f && v[CToilet] > 16 && share(c, 0x6A00u + uint32_t(day) * 16 + uint32_t(i)) < .8f) v[CToilet] = 3;
            else if (i + 1 < m && span[i + 1].at == OnWay && to > t + .5f && to == span[i + 1].from && d.n < kSegs - 12) to -= .2f;
            const float full = t + (hold + 1 - v[CToilet]) / s[CToilet];
            if (full < to - .02f && d.n < kSegs - 12) to = (std::max)(full, t + .02f);
        }
        for (int k = 0; k < Chans; ++k) o.v[k] = v[k];
        for (int k = 0; k < Chans; ++k) v[k] = clamp(v[k] + s[k] * (to - t), 0.f, kCap[k]);
        t = to;
    }
    d.thing = 0xFF;
    small_thing(c, p, day, d);
}

constexpr int kKept = 1536;
std::vector<Digest> kept;
std::vector<uint16_t> where;                                // citizen: his place in kept, + 1
std::vector<Tie> tied;                                      // who knows whom: one line for each two, by the other's number
std::vector<uint32_t> tied_at;
uint32_t turn = 0, turn_apart = 0;                          // the first two places are for those who only pass through (apart)
}

float needs_of(const Person& p) { return needs_sleep(p); }
std::wstring matter_words(uint16_t key, bool ko) { return key < kMatters ? std::wstring(ko ? kMatterSaid[key].ko : kMatterSaid[key].en) : std::wstring(); }
Person person(uint32_t c) {
    if (c < g.n) return g.person[c];
    // Nobody wrote about him: temper by lot, the rest from what the diary's book knows.
    Person p = {};
    uint8_t* t = &p.agg;
    for (uint32_t i = 0; i < 10; ++i) t[i] = uint8_t(20 + 30 * share(c, 0x80 + i) + 30 * share(c, 0x90 + i));
    p.purse = uint8_t(1 + 2.4f * share(c, 0xA0));
    p.age = uint8_t(g.world.book->age(c));
    p.standing = p.age < 5 ? Tot : p.age < 16 ? Pupil_ : p.age > 64 ? Retired_ : Works_;
    p.flags = g.world.book->woman(c) ? uint32_t(Woman) : 0u;
    if (p.age < 16) p.flags |= AtSchool_;
    if (p.age > 17 && share(c, 0xA2) < .4f) p.flags |= Drinker;
    p.courtesy = uint8_t(clamp(71 + 1.55f * (.24f * float(p.pat - 50) + .20f * float(p.war - 50) - .30f * float(p.agg - 50) + .12f * float(p.neat - 50) + .08f * float(p.pri - 50)) + (p.age > 60 ? 5 : p.age < 20 ? -7 : 0) + 14 * (share(c, 0xA7) - .5f), 6.f, 97.f));
    if (p.age > 3) { p.fame = uint8_t(25 + 55 * share(c, 0xA4)); p.roads = uint8_t(int(4 + 9 * share(c, 0xA5)) | int(1 + 7 * share(c, 0xA6)) << 4); }
    return p;
}
int ties(uint32_t c, const Tie** out) {
    if (c + 1 >= tied_at.size()) return 0;
    *out = tied.data() + tied_at[c];
    return int(tied_at[c + 1] - tied_at[c]);
}
int stages(uint32_t c, const Stage** out) {
    if (c >= g.n) return 0;
    *out = g.stage + g.person[c].stage;
    return g.person[c].stages;
}
int trade(int place) { return place >= 0 && uint32_t(place) < g.places ? g.trade[place] : 0; }
int lines(uint32_t c, int day, walkers::Line* out, int room) { return altered_on(c, day, out, g.world.book->day(c, g.world.book->plan(day), out, room), room); }
float arrival(const Person&, uint32_t c, const walkers::Line* l, int i) {
    if (i <= 0) return l[0].from;
    const auto& at = g.world.net->places;
    if (l[i].place >= at.n || l[i - 1].place >= at.n) return l[i].from;
    const auto &a = at[l[i - 1].place], &b = at[l[i].place];
    // Whoever is led walks as fast as the one who leads.
    return l[i].from + std::hypot(a.x - b.x, a.z - b.z) * 1.35f / (kMetre * (std::max)(.3f, g.world.book->pace(l[i].lead >= 0 ? uint32_t(l[i].lead) : c))) / 3600.f * kRate;
}
int day_of(double minute, float& hour) {
    const double d = std::floor((minute - 240) / 1440);
    hour = float((minute - d * 1440) / 60);
    return int(d);
}
const Digest& digest(uint32_t c, int day) {
    if (kept.empty()) { where.assign(65536, 0); kept.resize(kKept); }        // the one that is asked for comes last (no memory half-way)
    uint16_t k = where[c & 0xFFFF];
    if (k && kept[k - 1].who == c) { if (kept[k - 1].day == day && kept[k - 1].n) return kept[k - 1]; }
    else {
        k = apart ? uint16_t(turn_apart++ % 2 + 1) : uint16_t(turn++ % (kKept - 2) + 3);
        if (kept[k - 1].who != ~0u) where[kept[k - 1].who & 0xFFFF] = 0;
        where[c & 0xFFFF] = k;
    }
    fold(c, person(c), day, kept[k - 1]);
    return kept[k - 1];
}
void stale(uint32_t c) { if (!where.empty()) if (const uint16_t k = where[c & 0xFFFF]) if (kept[k - 1].who == c) kept[k - 1].n = 0; }
const Seg& seg_at(const Digest& d, float hour) {
    int a = 0, b = d.n;
    while (b - a > 1) { const int m = (a + b) / 2; if (d.seg[m].from <= hour) a = m; else b = m; }
    return d.seg[a];
}
}

using namespace in;
State state(uint32_t c, double minute) {
    State o = {};
    if (!g.on || c >= uint32_t(g.world.book->citizens())) return o;
    ++st.asked;
    if (is_gone(c, minute)) return o;
    float h = 4;
    const int day = day_of(minute, h);
    const Person p = person(c);
    const Digest& d = digest(c, day);
    const Seg& s = seg_at(d, h);
    const float in_ = h - s.from;
    float v[Chans];
    for (int k = 0; k < Chans; ++k) v[k] = clamp(s.v[k] + s.s[k] * in_, 0.f, kCap[k]);
    v[CFood] = soft(v[CFood], 60, 45); v[CRest] = soft(v[CRest], 62, 46); v[CToilet] = soft(v[CToilet], 72, 34); v[CCompany] = soft(v[CCompany], 66, 40); v[CFun] = soft(v[CFun], 70, 36);
    const Sky& k = sky(minute);
    const int doy = citizens::day_of_year(day);
    const DayAir& a = day_air(doy);
    const bool out = s.at == Outside || s.at == OnWay, asleep = s.at == Asleep, old = p.age > 64, child = p.age < 13;
    Felt f = {};
    traces(c, p, minute, f);

    // ---- what he needs
    float n[Needs];
    uint8_t comfort_why = Y_ache;
    n[Food] = v[CFood];
    n[Rest] = v[CRest] + (asleep ? 0.f : 6 * std::exp(-(h - 14.6f) * (h - 14.6f)));                   // after dinner everybody nods
    n[Toilet] = v[CToilet] + (out && k.air.warm < 6 ? 5.f : 0.f);
    n[Company] = v[CCompany];
    n[Fun] = v[CFun];
    {
        float most = 0, sum = 0;
        const auto hurts = [&](float much, uint8_t why) { sum += much; if (much > most) { most = much; comfort_why = why; } };
        if (out) {
            const bool shade = share(c, 45) < .58f;                         // has an umbrella
            hurts(k.air.rain * (shade ? 26.f : 62.f), Y_rain);
            hurts(clamp((7 - k.air.warm) * 2.6f, 0.f, 40.f) * (old || child ? 1.25f : 1.f), Y_cold);
            hurts(clamp((k.air.warm - 25) * 5, 0.f, 32.f) * (old ? 1.4f : 1.f), Y_heat);
            hurts(clamp((k.air.wind - .55f) * 60, 0.f, 24.f), Y_gale);
        } else if (a.hot && !asleep) hurts(10, Y_heat);
        if (!asleep) {
            hurts((p.flags & BadBack ? 17.f : 0.f) + (p.flags & (Chest | Ulcer | Heart) ? 8.f : 0.f) + (old ? .3f * float(p.age - 60) + (a.wet || a.frost ? 6.f : 0.f) : 0.f), Y_ache);
            hurts(v[CLegs] * (p.flags & BadBack || p.limits & (citizens::Knees | citizens::Frail | citizens::Expecting) ? .9f : .62f), Y_walk);
        }
        n[Comfort] = 5 + sum;
    }
    n[Money] = d.money;
    n[Safety] = 7 + .14f * float(50 - int(p.cou)) + (out ? k.dark * ((p.flags & Woman ? 22.f : 11.f) + (old ? 9.f : 0.f)) * (s.with ? .4f : 1.f) + 9 * k.air.fog : 0.f) + .06f * d.dread;
    if (asleep) n[Safety] = (std::min)(n[Safety], 6.f);
    for (int i = 0; i < Needs; ++i) o.need[i] = uint8_t(clamp(n[i] + f.add[Feelings + i], 0.f, 100.f) + .5f);
    // What bites most, each by its own teeth.
    static const float bite[Needs] = {1.f, .98f, 1.12f, .72f, .66f, .92f, .74f, 1.05f};
    float worst = -1;
    for (int i = 0; i < Needs; ++i) if (o.need[i] * bite[i] > worst) { worst = o.need[i] * bite[i]; o.why_need = uint8_t(i); }

    // ---- what he feels, and what it is mostly from
    struct Cause { float v = 0; uint32_t why = 0; } cause[Feelings];
    float e[Feelings] = {};
    const auto add = [&](int what, float much, uint32_t why) { e[what] += much; if (much > cause[what].v) cause[what] = {much, why}; };
    const auto day_ = [](uint8_t y) { return uint32_t(WhyDay) << 28 | y; };
    const auto need_ = [](uint32_t i) { return uint32_t(WhyNeed) << 28 | i; };
    const uint32_t matter = uint32_t(WhyMatter) << 28 | uint32_t(d.key) << 8 | d.which, sunshine = uint32_t(WhyWeather) << 28 | Y_sun;
    const uint32_t night_ = d.why_night == kMatterItself ? matter : day_(d.why_night);
    const float evening = smooth((h - 17) / 2), late = asleep ? 0.f : smooth((h - 21.5f) / 2);
    const float pressure = d.pressure * (s.at == AtPub || s.with ? .8f : s.at == AtHome ? .9f + .25f * late : 1.f);
    float stress = .72f * pressure + v[CLoad] + .22f * (std::max)(0.f, n[Rest] - 55) + .35f * (std::max)(0.f, n[Food] - 62) + .5f * (std::max)(0.f, n[Toilet] - 70) + .16f * (std::max)(0.f, n[Comfort] - 40);
    stress += .4f * (std::max)(0.f, f.add[Anger]) + .5f * (std::max)(0.f, f.add[Fear]) - .1f * float(p.pat - 50);

    e[Joy] = 34 + .22f * float(p.war - 50) + .3f * float(p.hum - 50) - .14f * float(p.wor - 50) + 16 * (share(c, 0x5000u + uint32_t(day)) - .5f);      // and which side of the bed
    e[Anger] = 5 + .16f * float(p.agg - 50) - .10f * float(p.pat - 50);
    e[Fear] = 3 + .07f * float(p.wor - 50);
    e[Sorrow] = 6 - .06f * float(p.hum - 50);
    e[Shame] = 2;
    e[Pride] = 9 + .17f * float(p.pri - 50);
    e[Fondness] = 13 + .22f * float(p.war - 50);
    add(Joy, d.bright, matter); add(Sorrow, d.dull, matter); add(Anger, d.cross, matter); add(Fear, d.dread, matter); add(Shame, d.shame, matter);
    if (d.stage_mood == SCheerful) add(Pride, .5f * d.bright, matter);
    if (p.flags & Widowed) add(Sorrow, 9 + (s.at == AtHome ? 5 * evening : 0.f), day_(Y_alone));
    add(Sorrow, .32f * (std::max)(0.f, n[Company] - 45), day_(Y_alone));
    if (s.at == AtPub || (s.with && !asleep) || s.at == AtVisit) { add(Joy, 11, day_(Y_friends)); add(Fondness, 13, day_(Y_friends)); }
    if (s.at == AtHome && !(p.flags & Alone) && (h > 17 || citizens::day_plan(day) == 5 || citizens::day_plan(day) == 6)) add(Fondness, 9 + .1f * float(p.war - 50), day_(Y_friends));
    if (p.flags & (HasSmall | HasBaby) && s.at == AtHome) add(Fondness, 8, day_(Y_friends));
    // needs that have gone too far sour everything
    add(Anger, .34f * (std::max)(0.f, n[Food] - 58), day_(d.hungry == 1 ? Y_missed_meal : Y_meal));
    add(Anger, .30f * (std::max)(0.f, n[Rest] - 66), h > 19 ? need_(Rest) : night_);
    add(Anger, .20f * (std::max)(0.f, n[Comfort] - 34), day_(comfort_why));
    add(Anger, .26f * (std::max)(0.f, n[Fun] - 52), need_(Fun));
    add(Anger, .30f * (std::max)(0.f, v[CLoad] - 14), day_(Y_shift));
    add(Fear, .34f * (std::max)(0.f, n[Safety] - 22), need_(Safety));
    add(Sorrow, .16f * (std::max)(0.f, n[Money] - 52), day_(Y_brass));
    // the weather
    if (out && k.dark < .5f && k.air.cloud < .4f && k.air.warm > 11 && k.air.warm < 27) add(Joy, 10, sunshine);
    else if (a.sunny) add(Joy, 4, sunshine);
    if (a.grey >= 5) add(Sorrow, 4 + 2.f * float(a.grey - 4), uint32_t(WhyWeather) << 28 | Y_grey);
    // the week
    if (p.standing == Works_ || p.standing == Pupil_) {
        const int plan = citizens::day_plan(day);
        if (plan == 4) add(Joy, 4 + 9 * smooth((h - 14) / 3), uint32_t(WhyTown) << 28 | Y_friday);
        if (plan == 0 && h < 13) { add(Sorrow, 6, uint32_t(WhyTown) << 28 | Y_monday); e[Joy] -= 4; }
    }
    // the town
    for (const Town& t : kTown) {
        const int ago = ((doy - t.doy) % 365 + 365) % 365;
        if (ago > 8 || (t.who && !(p.flags & t.who))) continue;
        const float since = float(ago) * 24 + h - t.hour;
        if (since < 0) continue;
        // A third of them do not care about it, and say so; the rest more or less.
        const float cares = share(c, 0x300u + uint32_t(t.doy)), least = t.who ? .06f : .34f;
        if (cares < least) continue;
        const float w = std::exp(-since / t.lasts) * (.35f + .95f * (cares - least) / (1 - least));
        const uint32_t why = uint32_t(WhyTown) << 28 | t.why;
        if (t.joy) add(Joy, t.joy * w, why);
        if (t.sorrow) add(Sorrow, t.sorrow * w, why);
        if (t.anger) add(Anger, t.anger * w, why);
        if (t.why == Y_won && p.flags & Rovers) add(Pride, .5f * t.joy * w, why);
    }
    if (p.flags & Rovers)
        for (int back = 0; back < 3; ++back) {
            const int r = saturday(((doy - back) % 365 + 365) % 365);
            const float since = float(back) * 24 + h - 16.8f;
            if (!r || since < 0) continue;
            const float w = std::exp(-since / 14);
            const uint32_t why = uint32_t(WhyTown) << 28 | uint32_t(r > 0 ? Y_won : Y_lost);
            if (r > 0) add(Joy, 26 * w, why); else { add(Sorrow, 13 * w, why); add(Anger, 11 * w, why); }
        }
    // the small thing of the day
    const bool stuck = d.thing != 0xFF && h >= d.thing_at;
    const uint32_t small_ = uint32_t(WhyDay) << 28 | 0x100u | d.thing;
    if (stuck) {
        const Small& q = kSmall[d.thing];
        const float w = std::exp(-(h - d.thing_at) / q.hours) * (.75f + .5f * share(c, 0x400u + uint32_t(day)));
        for (const Pair& u : {q.a, q.b})
            if (u.much) add(u.feel, float(u.much) * w * (u.feel == Anger ? .5f + .01f * p.agg : u.feel == Shame ? .5f + .01f * p.pri : 1.f), small_);
    }
    // what happened to him
    for (int i = 0; i < Feelings; ++i) add(i, f.add[i], f.by[i] ? uint32_t(WhyDeed) << 28 | f.by[i] : 0u);
    e[Joy] -= .20f * stress + .20f * (std::max)(0.f, worst - 62) + .35f * e[Sorrow];
    if (v[CDrink] > 6) { add(Joy, .32f * v[CDrink], day_(Y_drink)); e[Fear] *= .6f; }
    if (asleep) for (float& q : e) q *= .35f;
    if (child) { e[Anger] *= .75f; e[Fondness] += 8; e[Joy] += 7; }
    for (int i = 0; i < Feelings; ++i) o.feel[i] = uint8_t(clamp(e[i], 0.f, 100.f) + .5f);
    o.stress = uint8_t(clamp(asleep ? .3f * stress : stress, 0.f, 100.f) + .5f);
    o.energy = uint8_t(clamp(103 - .92f * o.need[Rest] - (p.flags & (Heart | Chest) ? 8.f : 0.f) - (old ? .4f * float(p.age - 60) : 0.f) - .12f * o.feel[Sorrow] + .15f * o.feel[Joy], 0.f, 100.f) + .5f);

    // ---- the one word: whatever stands furthest over the mark at which one sees it
    struct Mark { uint8_t mood; float v, from; uint32_t why; };
    const Mark mark[] = {
        {Cheerful, float(o.feel[Joy]), 40, cause[Joy].v > 5 ? cause[Joy].why : 0u},
        {Tired, float(o.need[Rest]), 71, h < 15 || d.lost > 1.6f ? night_ : need_(Rest)},
        {Tense, float(o.stress), 48, d.pressure > 1.4f * v[CLoad] ? matter : day_(Y_shift)},
        {Cross, float(o.feel[Anger]), 21, cause[Anger].why},
        {Low, float(o.feel[Sorrow]), 30, cause[Sorrow].why},
        {Afraid, float(o.feel[Fear]), 46, cause[Fear].why},
        {Tender, float(o.feel[Fondness]), 35, cause[Fondness].why},
        {Proud, float(o.feel[Pride]), 25, cause[Pride].why},
        {Tipsy, v[CDrink], 17, day_(Y_drink)}};
    float best = 0;
    o.mood = Even;
    o.why = worst > 68 ? need_(o.why_need) : pressure > 30 ? matter : stuck && h - d.thing_at < 1.4f * kSmall[d.thing].hours ? small_ : pressure > 9 ? matter : worst > 58 ? need_(o.why_need) : 0u;
    for (const Mark& q : mark) {
        const float over = (q.v - q.from) / (100 - q.from);
        if (over > best) { best = over; o.mood = q.mood; o.why = q.why; }
    }

    // ---- and what of it anybody could see. He holds it back as far as his manners go; it holds less at home and among his own,
    // after a drink, worn out, and when he has swallowed the same thing before. Envy and hatred are held hardest, a smile hardly.
    if (asleep) return o;
    const float own = s.at == AtHome ? 1.f : s.at == AtVisit ? .6f : s.with ? .45f : s.at == AtPub ? .35f : 0.f;
    const float hold = (18 + .62f * float(p.courtesy)) * (1 - .35f * own) * (1 - .45f * clamp(v[CDrink] / 45, 0.f, 1.f)) * (1 - .20f * clamp((float(o.need[Rest]) - 62) / 30, 0.f, 1.f)) * (1 - .04f * clamp(f.times - 1, 0.f, 3.f));
    static const float keel[Feelings] = {44, 7, 5, 9, 3, 12, 20, 0};                        // so much of it is nothing in particular
    static const float held[Feelings] = {.82f, 1.f, .8f, .95f, .9f, 1.f, .7f, .34f};
    static const uint8_t face[Feelings] = {Cheerful, Cross, Afraid, Low, Tense, Proud, Tender, Afraid};
    float most = 0;
    const auto shows = [&](float much, uint8_t mood) { if (much > most) { most = much; o.seems = mood; } };
    for (int i = 0; i < Feelings; ++i) {
        const float x = (std::max)(0.f, (float(o.feel[i]) - keel[i]) * 100 / (100 - keel[i])), to = hold * held[i] * (child ? .7f : 1.f);
        float w = x <= to ? .27f * x : (std::min)(100.f, .27f * to + (x - to) * (1 + .03f * (std::max)(0.f, x - 85)));
        if (i == Joy) w = (std::min)(w, 40.f);
        else if (f.add[i] < 20) w = (std::min)(w, float(kHeld));                              // nothing has happened to him just now: he is short with people, no more
        o.shown[i] = uint8_t(w + .5f);
        shows(w, face[i]);
    }
    if (o.need[Rest] > 90) shows(8 + .6f * float(o.need[Rest] - 90), Tired);
    if (o.need[Comfort] > 72) shows(8 + .3f * float(o.need[Comfort] - 72), Tired);
    if (v[CDrink] > 24) shows(8 + .7f * (v[CDrink] - 24), Tipsy);
    o.sign = uint8_t(most + .5f);
    if (o.sign < kSign) o.seems = Even;
    return o;
}

// ------------------------------------------------------------------------------------------------ words
namespace { std::wstring said(const Said& s, bool ko) { return ko ? s.ko : s.en; } }
std::wstring mood_word(uint8_t m, bool ko) { return m < Moods ? said(kMoodSaid[m], ko) : std::wstring(); }
std::wstring need_word(uint8_t n, bool ko) { return n < Needs ? said(kNeedSaid[n], ko) : std::wstring(); }
std::wstring feeling_word(uint8_t f, bool ko) { return f < Feelings ? said(kFeelSaid[f], ko) : std::wstring(); }
std::wstring gauge_word(uint8_t n, bool ko) { return n < Needs ? said(kGaugeSaid[n], ko) : std::wstring(); }
std::wstring scale_word(uint8_t n, bool ko) { return n < kScales ? said(kScaleSaid[n], ko) : std::wstring(); }
std::wstring panel_word(const char* key, bool ko) {
    static const char* const keys[] = {"feels", "needs", "weight", "spirits", "you", "heard", "saw", "from", "stranger", "composed", "hides", "news"};
    static_assert(sizeof keys / sizeof *keys == kPanelKeys, "minds_words.txt, panel");
    for (int i = 0; i < kPanelKeys; ++i) if (!std::strcmp(key, keys[i])) return said(kPanelSaid[i], ko);
    return {};
}
std::wstring why_words(uint32_t citizen, const State& s, bool ko) {
    const uint32_t w = why_what(s.why);
    switch (why_kind(s.why)) {
    case WhyNeed: return need_word(uint8_t(w), ko);
    case WhyMatter: {                                       // the same matter, going well or badly
        std::wstring m = (w >> 8) < uint32_t(kMatters) ? said(kMatterSaid[w >> 8], ko) : std::wstring();
        if (s.mood == Cheerful || s.mood == Proud) m += ko ? kWhySaid[Y_well].ko : kWhySaid[Y_well].en;
        return m;
    }
    case WhyDeed: return in::named(w, citizen, ko);
    case WhyDay:
        if (!(w & 0x100u)) return why_said(w, ko);
        return (w & 0xFF) < uint32_t(kSmalls) ? std::wstring(ko ? kSmall[w & 0xFF].ko : kSmall[w & 0xFF].en) : std::wstring();
    case WhyWeather: case WhyTown: case WhyAilment: return why_said(w, ko);
    default: return {};
    }
}

// ------------------------------------------------------------------------------------------------ on and off
// Who knows whom is written in one place, townsfolk/relations.txt and what follows from it. Out of its facts comes one short
// line for each two, the first relation and his own warmth; only those who meet over a counter or at a bar come from minds.dat.
namespace {
uint8_t kind_of(uint8_t rel) {
    using namespace citizens;
    switch (rel) {
    case RMarriedTo: case RPartnerOf: case REngagedTo: return TMate;
    case RParentOf: case RStepParentOf: return TChild;
    case RChildOf: case RStepChildOf: return TParent;
    case RSiblingOf: case RHalfSiblingOf: return TSibling;
    case RExOf: return TEx;
    case RCourting: case RInLoveWith: return TLove;
    case RBestFriendOf: case RHasForBestFriend: case RFriendOf: return TFriend;
    case RSchoolWith: return TSchool;
    case RNextDoorTo: return TNext;
    case RClubmateOf: return TClub;
    case RServes: return TCustom;
    case RCustomerOf: return TKeeper;
    default: break;
    }
    const uint8_t f = relation(rel).family;
    return uint8_t(f == FKin ? TKin : f == FHouse ? THouse : f == FWork ? TWork : f == FAffection || f == FPast ? TFriend : TNone);
}
void knot(const citizens::Citizens& book) {
    tied.clear();
    tied_at.assign(1, 0);
    for (uint32_t c = 0; c < g.n; ++c) {
        int n = 0;
        const uint64_t* f = book.facts(c, n);
        const Tie *t = g.tie + g.person[c].tie, *const e = t + g.person[c].ties;
        const auto put = [&](Tie q) { if (q.kind != TNone || q.close) tied.push_back(q); };
        for (int i = 0; i < n;) {
            const citizens::Fact a = citizens::fact(f[i]);
            for (; t < e && t->who < a.to; ++t) if (t->kind == TKeeper || t->kind == TCustom || t->kind == TPub) put(*t);
            if (t < e && t->who == a.to) ++t;
            Tie q = {uint16_t(a.to), kind_of(a.rel), a.warmth};
            for (; i < n && citizens::fact(f[i]).to == a.to; ++i) if (q.kind == TNone) q.kind = kind_of(citizens::fact(f[i]).rel);
            if (a.to < g.n) put(q);
        }
        for (; t < e; ++t) if (t->kind == TKeeper || t->kind == TCustom || t->kind == TPub) put(*t);
        tied_at.push_back(uint32_t(tied.size()));
    }
}
}
bool open(const wchar_t* folder, const World& w, void (*report)(const char*, ...)) {
    close();
    g.world = w;
    g.on = w.book && w.book->ready() && w.net;
    if (!g.on) return false;
    if (!read(std::wstring(folder) + L"\\minds.dat", report) || g.n != uint32_t(w.book->citizens()) || g.places > w.net->places.n) {
        g.raw.clear();                                      // of another town, or not there: tempers by lot
        g.person = nullptr;
        g.n = g.places = g.nstage = g.ntie = 0;
    }
    knot(*w.book);
    // What his body will not do and what his work asks of it stands in his book: one source for everybody who asks.
    for (uint32_t c = 0; c < g.n; ++c) {
        Person& p = const_cast<Person&>(g.person[c]);
        const citizens::Body b = w.book->body(c);
        p.purse = b.purse;
        p.limits = b.limits;
        p.courtesy = uint8_t(w.book->courtesy(c));
        p.strain = uint8_t((p.strain & 0x3C) | (b.strain & 3) | (b.dull & 3) << 6);
        const auto set = [&](uint16_t limit, uint32_t flag) { if (b.limits & limit) p.flags |= flag; };
        set(citizens::Back, BadBack); set(citizens::Chest, Chest); set(citizens::Heart, Heart); set(citizens::Nerves, Nerves); set(citizens::Ears, Deaf);
    }
    news_open();
    act_open();
    return true;
}
void close() {
    g = Tables();
    kept.clear(); kept.shrink_to_fit();
    where.clear(); where.shrink_to_fit();
    st = Stats();
}
bool ready() { return g.on; }
double seconds() { return g.now.seconds; }
double clock() { return g.now.minute; }
void step(const Now& n) {
    if (!g.on) return;
    LARGE_INTEGER a, b, r;
    QueryPerformanceCounter(&a);
    st.asked = st.moves = 0;
    g.now = n;
    news_step(n);
    act_step(n);
    QueryPerformanceCounter(&b);
    QueryPerformanceFrequency(&r);
    const float ms = float(double(b.QuadPart - a.QuadPart) * 1000 / double(r.QuadPart));
    st.ms += (ms - st.ms) * .02f;
    st.worst = (std::max)(st.worst * .9995f, ms);
}
uint8_t sent_for(uint32_t c) {
    if (!g.on || c >= g.n) return NoTrade;
    const uint32_t f = person(c).flags;
    return f & Police ? Constable : f & Medic ? FirstAid : NoTrade;
}
Stats stats() {
    Stats o = st;
    o.bytes = g.raw.size() + tied.size() * sizeof(Tie) + tied_at.size() * 4 + kept.size() * sizeof(Digest) + where.size() * 2 + news_bytes() + act_bytes();
    return o;
}
} }
