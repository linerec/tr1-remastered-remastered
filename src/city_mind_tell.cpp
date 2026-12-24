// What one sees at a glance in somebody of Kingsmere: not how he is, but what sets him apart from how he usually is at this
// hour. Whoever is much as ever has nothing over his head. See city_mind.h, telling().
#include "city_mind_in.h"

#include <cstring>

#include "year_air.h"

namespace trmod { namespace minds {
namespace in {
namespace tells {
#include "minds_words.inl"
}
namespace {
// How he was at this hour on other days: the mean of five. Kept while he is about.
struct Usual { uint32_t who = ~0u; int hour = -1; float need[Needs] = {}, feel[Feelings] = {}, pressure = 0; };
const Usual& usual(uint32_t c, double minute) {
    static Usual kept[128];
    Usual& u = kept[c % 128];
    const int hour = int(std::floor(minute / 60));
    if (u.who == c && std::abs(u.hour - hour) < 2) return u;
    u = Usual();
    u.who = c;
    u.hour = hour;
    static const int back[] = {1, 2, 3, 5, 7};
    for (int d : back) {
        const State s = state(c, minute - d * 1440.);
        for (int i = 0; i < Needs; ++i) u.need[i] += s.need[i] * .2f;
        for (int i = 0; i < Feelings; ++i) u.feel[i] += s.feel[i] * .2f;
        float h = 0;
        u.pressure += digest(c, day_of(minute - d * 1440., h)).pressure * .2f;
    }
    return u;
}
void put(std::wstring& s, const wchar_t* what, const std::wstring& with) {
    const size_t n = std::wcslen(what);
    for (size_t i = 0; (i = s.find(what, i)) != std::wstring::npos; i += with.size()) s.replace(i, n, with);
}
std::wstring first_name(uint32_t c, bool ko) {
    const std::wstring s = g.world.book->name(c, ko);
    return s.substr(0, s.find(L' '));
}
std::wstring said(const Said& q, const std::wstring& x, bool ko) {
    std::wstring s = ko ? q.ko : q.en;
    put(s, L"{x}", x);
    put(s, L"{p}", x);
    if (ko) particles(s);
    return s;
}
}
}

using namespace in;
Telling inside(const Glance& w, bool ko) {
    using namespace tells;
    Telling out;
    if (!g.on || w.citizen >= uint32_t(g.world.book->citizens())) return out;
    const uint32_t c = w.citizen;
    const double minute = g.now.minute;
    const Usual u = usual(c, minute);
    const State s = w.state ? *w.state : state(c, minute);
    const Person p = person(c);
    float hour = 0;
    const int day = day_of(minute, hour);
    const Digest d = digest(c, day);
    const auto need = [&](int i) { return float(s.need[i]) - u.need[i]; };
    const auto feel = [&](int i) { return float(s.feel[i]) - u.feel[i]; };
    const auto line = [&](float v, float from, float to) { return clamp((v - from) / (to - from), 0.f, 1.f); };
    std::wstring x, why = why_words(c, s, ko);
    const auto offer = [&](uint8_t key, float strength, uint8_t tone, const std::wstring& with = std::wstring(), const std::wstring& reason = std::wstring()) {
        strength *= .88f + .24f * share(c, 0xE00u + key);   // two who are the same are not the same
        if (strength <= out.strength) return;
        out.strength = strength;
        out.tone = tone;
        out.key = key;
        x = with;
        why = reason;
    };
    const bool small_ = why_kind(s.why) == WhyDay && why_what(s.why) & 0x100u;
    const std::wstring small = small_ ? why_words(c, s, ko) : std::wstring();
    // Every feeling has its own cause: he may laugh at her dance and be cross about the shove.
    Felt from;
    traces(c, p, minute, from);
    const auto because = [&](int f) { return from.by[f] && from.most[f] > 8 ? named(from.by[f], c, ko) : std::wstring(); };
    const auto by_her = [&](int f) { Deed e; return from.by[f] && from.most[f] > 8 && deed_of(from.by[f], e) && e.who == kLara; };

    // ---- Lara, first of all
    if (w.bond) {
        const Bond& b = *w.bond;
        // Side by side, not added up: he may look up to her and be afraid of her.
        const bool fears = b.fear > 22 || (by_her(Fear) && s.feel[Fear] > 40);
        if (fears) offer(b.admiration > 34 && b.liking > -20 ? T_awe : T_afraid_lara, 1.1f, Afraid, L"", because(Fear));
        if (b.liking < -45) offer(T_hates_lara, 1.13f + .0025f * float(s.feel[Anger]), Cross, L"", because(Anger).empty() ? because(Fear) : because(Anger));
        else if (b.liking < -10 && b.admiration > 24 && by_her(Anger)) offer(T_betrayed, 1.12f, Low, L"", because(Anger));
        if (!fears) {
            offer(T_fan, .16f + .0072f * b.admiration, Cheerful);
            offer(T_envies, .12f + .0075f * b.envy, Cross);
            offer(T_wary, .06f + .0085f * b.wariness, Tense);
        }
        if (by_her(Anger) && s.feel[Anger] > 20) offer(T_cross_lara, 1.08f, Cross, L"", because(Anger));
        if (b.debt > 8 || (by_her(Fondness) && s.feel[Fondness] > 34)) offer(T_grateful, 1.05f, Tender, L"", because(Fondness));
        if (w.heard) offer(T_heard_lara, .62f, Proud);
    }
    // ---- one of his own is dead
    { Deed e; if (from.by[Sorrow] && deed_of(from.by[Sorrow], e) && e.kind == Killed && e.to != as_who(c) && from.most[Sorrow] > 22) offer(T_grieves, 1.f + .0035f * from.most[Sorrow], Low, first_name(as_citizen(e.to), ko), because(Sorrow)); }
    // ---- what he cannot hide
    if (s.mood == Tipsy) offer(T_tipsy, .95f, Tipsy);
    if (s.feel[Surprise] > 26 && feel(Surprise) > 16) offer(T_startled, 1.f, Afraid, L"", because(Surprise));
    if (s.feel[Fear] > 36 && feel(Fear) > 12) offer(T_afraid, .9f, Afraid, L"", because(Fear));
    if (w.lost) offer(T_lost, .9f, Tense);
    if (w.late) offer(T_late, .85f, Tense);
    offer(T_lavatory, s.need[Toilet] > 72 ? .5f + .5f * line(s.need[Toilet], 72, 92) : 0.f, Tense);
    if (w.outside) {
        // Everybody is cold in a frost: it is worth a word only over those who feel it more than the rest.
        const float hardy = (p.age > 64 || p.age < 9 ? 1.1f : .82f) * (.35f + .8f * share(c, 0xE80));
        if (g.now.rain > .22f && !w.umbrella) offer(T_soaked, .42f + .5f * g.now.rain + .2f * share(c, 0xE81), Low);
        const float warm = w.warm;
        if (warm < 5) offer(T_cold, hardy * (.44f + .03f * (5 - warm)), Low);
        if (warm > 26) offer(T_hot, hardy * (.46f + .06f * (warm - 26)), Tired);
    }
    // ---- what he needs, if it is more than on other days
    if (s.need[Food] > 56) offer(T_hungry, .08f + .5f * line(s.need[Food], 56, 94) + .013f * (std::max)(0.f, need(Food)), Cross, L"", why_said(d.hungry == 1 ? Y_missed_meal : Y_meal, ko));
    if (hour < 15 && d.slept < needs_of(p) - 2.1f) offer(d.why_night == Y_baby ? T_baby : T_sleepless, .42f + .10f * (needs_of(p) - 2.1f - d.slept), Tired, L"", d.why_night == Y_baby ? std::wstring() : d.why_night == 0xFF ? matter_words(d.key, ko) : std::wstring(why_said(d.why_night, ko)));
    if (s.need[Rest] > 58) offer(T_tired, .10f + .46f * line(s.need[Rest], 58, 94) + .017f * need(Rest), Tired);
    if (s.need[Company] > 48) offer(T_lonely, .20f + .6f * line(s.need[Company], 48, 86) + .012f * need(Company), Low);
    if (s.need[Fun] > 46) offer(T_bored, .16f + .6f * line(s.need[Fun], 46, 84) + .014f * need(Fun), Even);
    if (w.waits > 60) offer(T_waiting, (std::min)(.62f, .20f + .0022f * w.waits) + .005f * float(50 - int(p.pat)), Cross);
    if (s.need[Comfort] > 34) offer(p.flags & BadBack ? T_back : p.limits & citizens::Knees ? T_knees : T_feet, .16f + .6f * line(s.need[Comfort], 34, 76) + .012f * need(Comfort), Tired);
    if (s.need[Money] > 56 && w.shopping) offer(T_skint, .25f + .5f * line(s.need[Money], 56, 92), Low);
    if (s.need[Safety] > 30) offer(T_uneasy, .30f + .5f * line(s.need[Safety], 30, 70), Afraid);
    // ---- what is on his mind: more as its day comes near
    if (d.many && d.pressure > 14) {
        const float v = .24f + .5f * line(d.pressure, 14, 72) + .016f * (d.pressure - u.pressure);
        if (d.stage_mood == SCheerful) offer(T_hopeful, .8f * v + .012f * d.bright, Cheerful, matter_words(d.key, ko));
        else if (d.key) offer(T_worried, v, Tense, matter_words(d.key, ko));
        else offer(T_mulling, v, Tense);                       // written by hand, his alone: he will say it himself
    } else if (d.bright > 11 && d.key) offer(T_hopeful, .26f + .013f * d.bright, Cheerful, matter_words(d.key, ko));
    // ---- the others
    const Tie* t = nullptr;
    const int n = ties(c, &t);
    const Tie *foe = nullptr, *love = nullptr;
    for (int i = 0; i < n; ++i) {
        if (t[i].close < 0 && (!foe || t[i].close < foe->close)) foe = t + i;
        if (t[i].kind == TLove && t[i].close > 0) love = t + i;
    }
    if (foe && foe->kind != TEx) offer(T_cross_with, (w.foe == foe->who ? .95f : .10f) + .016f * float(-foe->close - 12) + .010f * d.cross + .008f * (std::max)(0.f, feel(Anger)), Cross, first_name(foe->who, ko), d.cross > 6 ? matter_words(d.key, ko) : std::wstring());
    if (love) offer(T_in_love, (w.with == love->who ? .9f : .40f) + .004f * float(s.feel[Fondness]), Tender, L"", first_name(love->who, ko));
    if (w.with != kNobody) for (int i = 0; i < n; ++i) if (t[i].who == w.with && t[i].close > 40 && t[i].kind != TChild) offer(T_fond_of, .24f + .0022f * t[i].close + .010f * feel(Fondness), Tender, first_name(w.with, ko));
    // ---- the one beside him is something to him. What Lara knows is said as it is; what she does not, one sees all the same.
    if (w.by != kNobody) {
        int m = 0;
        const int doy = citizens::day_of_year(day);
        const uint64_t* f = g.world.book->between(c, w.by, m);
        const bool her = g.world.book->woman(w.by);
        for (int i = 0; i < m; ++i) {
            const citizens::Fact q = citizens::fact(f[i]);
            const citizens::RelRow& r = citizens::relation(q.rel);
            if (!g.world.book->holds(f[i], doy) || (r.family != citizens::FMatters && r.family != citizens::FFollows && r.family != citizens::FAffection && q.rel != citizens::RExOf)) continue;
            const bool strained = r.feel[citizens::GWarmth] < 0 || r.feel[citizens::GTrust] < 0 || r.feel[citizens::GDebt] > 20 || r.feel[citizens::GWariness] > 24 || q.rel == citizens::RHidesFrom || q.rel == citizens::RAwkwardWith;
            const bool soft_ = q.rel == citizens::RInLoveWith || q.rel == citizens::ROnceLoved || q.rel == citizens::RAdmires || q.rel == citizens::RNervousOf || q.rel == citizens::RCourting;
            if (!strained && !soft_) continue;
            const bool knows = lara_knows(c, w.by, q.rel);
            const std::wstring what = ko ? (her ? r.her_ko : r.his_ko) : (her ? r.her : r.him), name = first_name(w.by, ko);
            offer(knows ? T_this_is : strained ? T_uneasy_with : T_flustered, (knows ? .70f : .62f) + (r.family == citizens::FMatters ? .08f : 0.f) + .0022f * float(-r.feel[citizens::GWarmth]), strained ? Tense : Tender,
                  knows ? name + L", " + what : name, knows ? std::wstring() : L"");
        }
    }
    // ---- what he feels, against his other days
    if (s.feel[Anger] > 16) offer(T_cross, (std::min)(.95f, .16f + .022f * feel(Anger)), Cross, L"", small.empty() ? because(Anger) : small);
    if (s.feel[Sorrow] > 18) offer(T_sad, (std::min)(.95f, .18f + .020f * feel(Sorrow)), Low, L"", small.empty() ? because(Sorrow) : small);
    if (s.feel[Shame] > 14) offer(T_ashamed, .22f + .020f * feel(Shame), Tense, L"", small.empty() ? because(Shame) : small);
    if (s.feel[Pride] > 20) offer(T_proud, .20f + .018f * feel(Pride), Proud, L"", small.empty() ? because(Pride) : small);
    if (s.feel[Joy] > 44) offer(s.feel[Joy] > 66 ? T_lively : T_happy, .14f + .017f * feel(Joy), Cheerful, L"", !because(Joy).empty() ? because(Joy) : small.empty() ? why_kind(s.why) != WhyNeed && s.mood == Cheerful ? why_words(c, s, ko) : std::wstring() : small);
    if (s.stress > 46) offer(T_nervy, .18f + .5f * line(s.stress, 46, 84), Tense);
    if (w.sights) offer(T_sights, .30f, Even);

    if (out.strength < kTells) { out.word.clear(); out.why.clear(); return out; }
    out.word = said(kTellSaid[out.key], x, ko);
    out.why = why;
    return out;
}
// What anybody could see from across the street, and mostly that is nothing: he is polite, and he is all right.
Telling telling(const Glance& w, bool ko) {
    using namespace tells;
    Telling out;
    if (!g.on || w.citizen >= uint32_t(g.world.book->citizens())) return out;
    const uint32_t c = w.citizen;
    const State s = w.state ? *w.state : state(c, g.now.minute);
    const Person p = person(c);
    const auto offer = [&](uint8_t key, float strength, uint8_t tone) { if (strength > out.strength) { out.strength = strength; out.key = key; out.tone = tone; } };
    const float shows = s.sign;
    if (w.outside) {
        if (g.now.rain > .22f && !w.umbrella) offer(T_soaked, 16, Low);
        if (w.warm < 3 && share(c, 0xE80) > .88f) offer(T_cold, 12, Low);
        if (w.warm > 27 && share(c, 0xE80) > .88f) offer(T_hot, 12, Tired);
    }
    if (w.late) offer(T_hurried, 18, Tense);
    if (w.lost) offer(T_lost, 17, Tense);
    if (s.need[Comfort] > 60 && (p.flags & BadBack || p.limits & citizens::Knees) && p.age > 34) offer(p.flags & BadBack ? T_back : T_knees, 13, Tired);
    if (s.sign >= kSign) {
        const bool plain = s.sign >= kPlain, loud = s.sign >= kLoud;
        switch (s.seems) {
        case Tired: offer(T_tired, shows, Tired); break;
        case Tipsy: offer(T_tipsy, shows + 4, Tipsy); break;
        case Cheerful: offer(plain ? T_lively : T_amused, shows, Cheerful); break;
        case Cross: offer(loud ? T_beside : plain ? T_cross : T_put_out, shows + 2, Cross); break;
        case Low: offer(loud ? T_weeps : plain ? T_sad : T_downcast, shows + 2, Low); break;
        case Afraid: offer(s.shown[Surprise] > s.shown[Fear] ? T_startled : plain ? T_afraid : T_on_guard, shows + 2, Afraid); break;
        case Tense: offer(T_ashamed, shows, Tense); break;
        case Proud: offer(T_proud, shows, Proud); break;
        default: break;
        }
    }
    if (out.strength < kSign) { out = Telling(); return out; }
    out.word = ko ? kTellSaid[out.key].ko : kTellSaid[out.key].en;
    return out;
}
std::wstring mixture_word(const Bond& b, bool ko) {
    citizens::Stance s;
    const int8_t v[citizens::GCount] = {b.liking, b.admiration, b.envy, b.trust, b.fear, b.wariness, b.respect, b.debt};
    std::memcpy(s.g, v, sizeof v);
    const citizens::Mixture* m = citizens::mixture(s);
    return m ? std::wstring(ko ? m->name_ko : m->name) : std::wstring();
}
std::wstring going(const Glance& w, bool ko) {
    using namespace tells;
    if (!g.on || w.place < 0) return {};
    static const uint8_t key[] = {G_home, G_work, G_school, G_shop, G_lunch, G_pub, G_home, G_see, G_market, G_rest, G_station};
    uint8_t k = w.purpose < sizeof key ? key[w.purpose] : uint8_t(G_shop);
    if (w.there) k = w.purpose == walkers::ToMarket ? uint8_t(G_market) : uint8_t(G_here);
    std::wstring s = said(kWaySaid[k], g.world.book->place(w.place, ko, true), ko);
    if (w.with != kNobody) {
        s += L", " + said(kWaySaid[G_with], first_name(w.with, ko), ko);
        int m = 0;
        const uint64_t* f = g.world.book->between(w.citizen, w.with, m);
        if (m) {                                            // and who that is to him, as he would say it
            const citizens::Fact q = citizens::fact(f[0]);
            const citizens::RelRow& r = citizens::relation(q.rel);
            const wchar_t* what = g.world.book->woman(w.with) ? (ko ? r.her_ko : r.her) : (ko ? r.his_ko : r.him);
            if (what && *what && lara_knows(w.citizen, w.with, q.rel)) s += std::wstring(L" (") + what + L")";
        }
    }
    return s;
}
} }
