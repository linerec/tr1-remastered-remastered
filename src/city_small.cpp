// Small talk without a companion: see city_small.h. matched(), holds() and the choice of a line are small.py's, rule by rule.
#include "city_small.h"
#include "dagger_shen_news.h" // DAGGER shen
#include "city_particles.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <map>
#include <set>

#include "almanac.h"
#include "city_mind.h"
#include "city_net.h"
#include "city_people.h"

namespace trmod { namespace small {
namespace {
struct Row { const char* cond; const wchar_t *en, *ko, *formal, *plain; };               // formal, plain: null, the same
struct Line2 { int who; const wchar_t *en, *ko, *plain; };
struct Exchange { const char *key, *cond; int at, n; };
struct Two { const char* tag; int height; };
struct Topic { const char *key, *tone, *act; const wchar_t *in_en, *in_ko; int at, n; };  // ".x": a section of the talk files, not found by words
struct Job { const char* title; int at, n; };
struct Mark { const char* key; const wchar_t *en, *ko; int then, many, later, later_n; };
struct Back { const char *key, *after, *cond; int ask, ask_n, mark, marks; };
struct Question { const char *key, *cond; const wchar_t *en, *ko; };
struct Said { const char* kind; const wchar_t *en, *ko; };
struct Guest { const char *npc, *how; int at, n; };
struct Doing { const char* pastime; const wchar_t *en, *ko, *formal; };
#include "city_small_words.inl"

constexpr size_t kKeep = 90;                                // so many of the last answers in the street are not said again if there is another
constexpr int kOften = 26;

// ---- what is remembered, while the game runs
struct Memory {
    std::deque<const wchar_t*> lately;                      // the words of kRows, as they stand there
    std::deque<int> shown, heard;                           // questions of kQuestions; of kExchanges
    uint32_t with = ~0u;                                    // the talk going on
    double at = -1e9;
    std::set<std::string> asked;                            // topics of this talk
    std::set<std::wstring> said;
    std::wstring last;
    int back = -1;                                          // of kBacks: he waits for her answer
    bool asked_back = false, greeted = false, told = false, deed = false;       // deed: he has spoken of what she did
    int turns = 0;
    uint32_t touches = 0;                                   // contacts so far, for the dice
    std::map<std::wstring, double> touched;                 // what was said at one, and when
    double touched_at = -1e9;                               // the last of them
    std::map<uint32_t, std::vector<std::pair<std::string, std::string>>> marks;          // which of the three she took
    std::map<std::string, double> hinted;                   // when she was told of an occasion
    std::map<uint32_t, double> met;                         // when they last spoke, in minutes
    std::map<uint32_t, std::pair<int, int>> meets;          // on which day he last greeted her, and the how manieth time
    struct Saw { float before = -1, last = -1, spoke = -1; };                   // of her open car, in minutes: the time before this one, now, and when he said something to her
    std::map<uint32_t, Saw> car;
    float aloud[3] = {-1, -1, -1};                          // when the mechanic, the constable, the rival last spoke of it
    const Topic* topic = nullptr;                           // the one that was said last
    thought::Shown face{};
} m;
constexpr float kSitting = 90;                              // minutes: after that it is another time that he sees it

std::map<std::string, std::vector<int>> gave;                // of the guests: which of his lines each has said, the last ones

uint32_t mix(uint32_t v) { v ^= v >> 16; v *= 0x7feb352du; v ^= v >> 15; v *= 0x846ca68bu; return v ^ v >> 16; }
uint32_t dice(uint32_t a, uint32_t b) { return mix(a * 0x9e3779b1u ^ b * 0x85ebca6bu ^ 0x3c6ef372u); }
float share(uint32_t a, uint32_t b) { return float(dice(a, b) >> 8) * (1.f / 16777216.f); }
int hash(const char* s) { uint32_t h = 2166136261u; for (; *s; ++s) h = (h ^ uint8_t(*s)) * 16777619u; return int(h & 0x7FFFFFFF); }

const Topic* find_topic(const char* key) {
    for (const auto& t : kTopics) if (!std::strcmp(t.key, key)) return &t;
    return nullptr;
}

// ------------------------------------------------------------------------------------------------ the question
std::wstring bare(const std::wstring& question, bool ko) {
    std::wstring q;
    if (!ko) q = L" ";
    for (wchar_t c : question) {
        if (c >= L'A' && c <= L'Z') c = wchar_t(c + 32);
        if (c == 0x2019) c = L'\'';
        const bool plain = (c >= L'0' && c <= L'9') || (c >= L'a' && c <= L'z');
        if (ko) {
            if (plain || (c >= 0xAC00 && c <= 0xD7A3) || (c >= 0x3131 && c <= 0x3163) || c == L'?') q += c;
        } else if (plain || c == L'\'') q += c;
        else if (q.back() != L' ') q += L' ';
    }
    if (!ko && q.back() != L' ') q += L' ';
    return q;
}
bool in(const std::wstring& term, const std::wstring& q, bool ko) {
    if (term.empty()) return false;
    if (ko) return q.find(term) != std::wstring::npos;
    return q.find(term.back() == L'*' ? L" " + term.substr(0, term.size() - 1) : L" " + term + L" ") != std::wstring::npos;
}
// One alternative of a pattern, "a+b!c" or "=whole!c": how many letters of the question it explains, 0 none, 99 all of it.
int weigh(const wchar_t* from, const wchar_t* to, const std::wstring& q, const std::wstring& plain, bool ko) {
    const bool whole = *from == L'=';
    if (whole) ++from;
    const wchar_t* nots = std::find(from, to, L'!');
    int n = 0;
    if (whole) { if (plain != std::wstring(from, nots)) return 0; n = 99; }
    else for (const wchar_t* a = from; a < nots;) {
        const wchar_t* b = std::find(a, nots, L'+');
        const std::wstring term(a, b);
        if (!in(term, q, ko)) return 0;
        n += int(term.size()) * (ko ? 2 : 1);
        a = b < nots ? b + 1 : nots;
    }
    while (nots < to) {
        const wchar_t* b = std::find(nots + 1, to, L'!');
        if (in(std::wstring(nots + 1, b), q, ko)) return 0;
        nots = b;
    }
    return n;
}
const Topic* match(const std::wstring& question, bool ko, bool& sure) {
    const std::wstring q = bare(question, ko);
    std::wstring plain = q;
    if (ko) while (!plain.empty() && plain.back() == L'?') plain.pop_back();
    else { while (!plain.empty() && plain.back() == L' ') plain.pop_back(); if (!plain.empty() && plain[0] == L' ') plain.erase(0, 1); }
    int best = 0;
    const Topic* top = nullptr;
    for (const auto& t : kTopics) {
        const wchar_t* s = ko ? t.in_ko : t.in_en;
        while (*s) {
            const wchar_t* e = wcsstr(s, L", ");
            if (!e) e = s + wcslen(s);
            const int n = weigh(s, e, q, plain, ko);
            if (n > best) { best = n; top = &t; }
            s = *e ? e + 2 : e;
        }
    }
    const int size = int(plain.size()) * (ko ? 2 : 1);
    sure = top && (best == 99 || (ko ? size <= 34 : std::count(plain.begin(), plain.end(), L' ') < 8) || best * 2.8f >= size);
    return top;
}

// ------------------------------------------------------------------------------------------------ what holds
using Tags = std::set<std::string>;
bool one(const std::string& c, const Tags& t, const int num[4]) {       // num: a d h and the date as 1231
    if (c.empty()) return true;
    if (c.size() > 4 && c[2] == '-' && c[0] >= '0' && c[0] <= '9') {    // MM-DD or MM-DD..MM-DD
        const auto day = [](const char* s) { return atoi(s) * 100 + atoi(s + 3); };
        const int a = day(c.c_str()), b = c.size() > 10 ? day(c.c_str() + 7) : a;
        return num[3] >= a && num[3] <= b;
    }
    if (c.size() > 2 && (c[1] == '<' || c[1] == '>') && c[2] >= '0' && c[2] <= '9') {
        const int v = c[0] == 'a' ? num[0] : c[0] == 'd' ? num[1] : c[0] == 'h' ? num[2] : -1, w = atoi(c.c_str() + 2);
        return v >= 0 && (c[1] == '<' ? v < w : v > w);
    }
    if (c[0] == '!') return !t.count(c.substr(1));
    for (size_t i = 0; i <= c.size();) {
        const size_t e = (std::min)(c.find('/', i), c.size());
        if (t.count(c.substr(i, e - i))) return true;
        i = e + 1;
    }
    return false;
}
template <class F> void words_of(const char* s, F&& f) {
    while (*s) {
        while (*s == ' ') ++s;
        const char* e = s;
        while (*e && *e != ' ') ++e;
        if (e > s) f(std::string(s, e));
        s = e;
    }
}
bool all_hold(const char* cond, const Tags& t, const int num[4]) {
    bool ok = true;
    words_of(cond, [&](const std::string& c) { ok = ok && (c.back() == '}' || one(c, t, num)); });
    return ok;
}

struct Match_ { int day, how; float kick; };
constexpr Match_ kBig[] = {{105, 1, 19.75f}, {122, 1, 15}, {130, 1, 15}, {136, 1, 15}, {260, 1, 19.75f}, {286, -1, 15}, {359, 1, 15}};
// How it ends: 1 0 -1, 9 none that day; kick: when it begins.
int match_on(int doy, float& kick) {
    kick = 15;
    for (const auto& q : kBig) if (q.day == doy) { kick = q.kick; return q.how; }
    return almanac::date(doy).weekday == 5 && !(doy > 130 && doy < 220) && doy != 248 ? saturday(doy) : 9;
}

struct Talker {
    const citizens::Citizens& book;
    const Now& now;
    Tags tags;
    int num[4] = {};
    int doy = 0, years = 0;
    int close_ = -1;                                        // to another of the town: 1 plainly, 0 politely; -1 he speaks to Lara
    std::string title;
    std::vector<std::string> pastimes;
    std::map<std::string, std::wstring> kept;               // slots already looked up

    Talker(const citizens::Citizens& b, const Now& n) : book(b), now(n) { gather(); }

    void put(const char* t) { tags.insert(t); }
    void day_tags(const char* before, int day) {
        walkers::Line l[24];
        const int n = book.day(now.citizen, book.plan(day), l, 24);
        bool work = false, school = false;
        for (int i = 0; i < n; ++i) { work |= l[i].purpose == walkers::ToWork; school |= l[i].purpose == walkers::ToSchool; }
        tags.insert(std::string(before) + (work ? "_work" : school ? "_school" : "_free"));
    }
    // ToStation is a ride since the diaries have the buses in them: to a train only where the place is the station.
    const char* word(const walkers::Line& l) const {
        switch (l.purpose) {
        case walkers::ToWork: return "work";
        case walkers::ToSchool: return "school";
        case walkers::ToShop: case walkers::ToLunch: return "shop";
        case walkers::ToPub: return "pub";
        case walkers::ToSee: return "see";
        case walkers::ToMarket: return "market";
        case walkers::ToRest: return "rest";
        case walkers::ToStation: return now.at && l.place < book.places() && now.at[l.place].kind == traffic::Station ? "station" : "bus";
        default: return nullptr;
        }
    }
    void gather() {
        const uint32_t c = now.citizen;
        doy = citizens::day_of_year(now.day);
        const auto date = almanac::date(doy);
        const float hour = now.minute / 60.f, h = hour < 4 ? hour + 24 : hour;
        num[0] = book.age(c); num[1] = doy; num[2] = now.minute / 60; num[3] = date.month * 100 + date.day;
        // his temper, as far as a stranger gets to see it: townsfolk/mind.py manners()
        static const char* const kTrait[10] = {"agg", "cou", "war", "tal", "hum", "neat", "pat", "tru", "pri", "wor"};
        const int polite = book.courtesy(c);
        if (const uint8_t* t = book.temper(c))
            for (int i = 0; i < 10; ++i) if (t[i] >= 60 || t[i] <= 40) tags.insert(std::string(kTrait[i]) + (t[i] >= 60 ? '+' : '-'));
        if (polite < 45) put("blunt");
        else { tags.erase("agg+"); if (polite >= 60) { tags.erase("tru-"); tags.erase("pat-"); } }
        // what he is, out of citizens.dat: "worker hasmate kidsn h_dog title=assistant years=7"
        words_of(book.ways(c), [&](const std::string& w) {
            if (!w.compare(0, 6, "title=")) title = w.substr(6);
            else if (!w.compare(0, 6, "years=")) years = atoi(w.c_str() + 6);
            else { tags.insert(w); if (!w.compare(0, 2, "h_")) pastimes.push_back(w.substr(2)); }
        });
        if (!tags.count("visitor")) put("local");
        put(num[0] < 18 ? "child" : "grown");
        put(book.manner(c) == 1 ? "lv1" : "lv0");
        // his day
        walkers::Line l[24];
        const int n = book.day(c, book.plan(hour < 4 ? now.day - 1 : now.day), l, 24);
        const char* at = now.doing ? word(*now.doing) : nullptr;
        if (at) tags.insert(std::string(now.there ? "now_" : "to_") + at);
        if (now.doing && now.doing->purpose == walkers::ToHome && !now.there) put("going_home");
        const uint32_t kind = now.at && now.here >= 0 ? now.at[now.here].kind : 0;
        if (now.there && kind == traffic::BusStop) put("at_stop");
        if (now.there && kind == traffic::Station) put("at_station");
        int done = 0;
        for (int i = 0; i + 1 < n; ++i)
            if (const char* w = word(l[i])) if (l[i + 1].from <= h) { tags.insert(std::string("did_") + w); ++done; }
        if (tags.count("now_work")) tags.erase("did_work");
        else if (!done && !tags.count("now_school") && !tags.count("now_shop") && !tags.count("now_see") && !tags.count("now_market")) put("did_none");
        day_tags("yes", now.day - 1);
        day_tags("tom", now.day + 1);
        // the hour, the day, the weather
        put(hour >= 4 && hour < 11.5f ? "morning" : "later");
        if (hour >= 21 || hour < 5.5f) put("night");
        if (now.rain) put("rain");
        if (now.fog) put("fog");
        if (now.snow) put("snow");
        if (!now.rain && !now.snow && !now.fog) put("dry");
        if (now.hot && !now.rain && !now.fog && !now.snow) put("hot");
        if (now.holiday) put("holiday");
        if (date.weekday > 4) put("weekend");
        if (date.weekday == 2 || date.weekday == 4 || date.weekday == 5) put("marketday");              // as city_market_plan.h has it
        if (date.weekday == 4 && almanac::date((doy + 7) % 365).month != date.month) put("payday");
        float kick = 15;
        for (int back = 0; back < 3; ++back) {
            const int r = match_on((doy + 365 - back) % 365, kick);
            if (r != 9 && (back || hour >= kick + 1.8f)) { put(r > 0 ? "won" : r < 0 ? "lost" : "drew"); break; }
        }
        if (match_on(doy, kick) != 9 && hour < kick + 1.8f) put("matchday");
        if (match_on((doy + 1) % 365, kick) != 9) put("tom_match");
        if (match_on((doy + 364) % 365, kick) != 9) put("yes_match");
        if (doy > 136 && doy < 220) put("offseason");
        // how he is
        float trust = float((std::max)(8, (std::min)(62, 14)));
        if (const uint8_t* t = book.temper(c)) trust = (std::max)(8.f, (std::min)(62.f, 14 + .42f * t[7] + .12f * t[2]));
        if (now.state) {
            const auto& s = *now.state;
            switch (s.seems ? s.seems : s.mood) {
            case minds::Cheerful: case minds::Proud: case minds::Tipsy: put("merry"); break;
            case minds::Tired: put("tired"); break;
            case minds::Tense: put("tense"); break;
            case minds::Cross: put("cross"); break;
            case minds::Low: put("low"); break;
            case minds::Afraid: put("afraid"); break;
            case minds::Tender: put("tender"); break;
            default: break;
            }
            if (s.need[minds::Food] >= 74) put("hungry");
            if (s.need[minds::Rest] >= 68) put("tired");
            if (s.need[minds::Company] >= 62) put("lonely");
            if (s.need[minds::Fun] >= 66) put("bored");
            if (s.need[minds::Money] >= 76) put("broke");
            if (s.need[minds::Food] < 46) put("ate");
        }
        // she and he
        const double t = now.day * 1440. + now.minute;
        const auto it = m.met.find(c);
        double last = it == m.met.end() ? -1 : it->second;
        if (now.bond) {
            trust += now.bond->trust;
            if (now.bond->talks && last < 0 && now.bond->last >= 0 && now.bond->last <= t) last = now.bond->last;
            if (now.bond->liking <= -18 || now.bond->trust <= -20) put("sour");
            if (now.bond->fear >= 25) put("wary");
        }
        if (trust >= 58 && !tags.count("sour")) put("friend");
        put(last < 0 ? "firsttalk" : t - last < 1200 ? "today" : t - last < 7 * 1440 ? "days" : "faded");
        if (last < 0) put("never");
        put(now.knows == 3 ? "knowsher" : now.knows == 2 ? "hername" : "unheard");
        if (m.with == c && m.turns > 1) put("talking");
        if (const auto w = m.meets.find(c); w != m.meets.end() && w->second.first == now.day) {
            if (w->second.second >= 2) put("third");
            if (w->second.second >= 4) put("fifth");
        }
        // her open car, and what he is to it
        if (title == "mechanic" || title == "bus_mechanic" || title == "lifeboat") put("ears");
        if (title == "constable" || title == "sergeant") put("constable");
        if (num[0] > 24 && num[0] < 72 && tags.count("h_car") && !tags.count("visitor") && !tags.count("ears") && !tags.count("constable") && book.body(c).purse >= 3) put("rich");
        if (num[0] > 43 && !tags.count("visitor") && came() < 1955) put("by61");
        if (now.car & CarHere) put("car_here");
        if (now.car & CarStop) put("car_stop");
        if (now.car & CarMarket) put("car_market");
        const uint8_t seen = car_bits(c, t);
        if (seen & 1) put("car_saw");
        if (seen & 2) put("car_said");
        if (!now.carsrc.empty()) put("car_told");
        const uint8_t round = car_talk(t);
        if (round & 1) put("heard_ear");
        if (round & 2) put("heard_law");
        if (round & 4) put("heard_rival");
        if (!now.deed[1].empty() && !of_you(now.deed[1]).empty()) put(now.deed_good ? "saw_good" : "saw_bad");
        else if (!now.told[1].empty() && !of_you(now.told[1]).empty() && !now.teller.empty()) put("told_of");
    }

    // The year he came to live here, out of what he says of his past; 0: he was born here, or does not say.
    int came() const {
        const std::wstring s = book.say(now.citizen, citizens::Past, false);
        for (const wchar_t* w : {L"came here in ", L"came over in "})
            if (const size_t i = s.find(w); i != std::wstring::npos) return _wtoi(s.c_str() + i + wcslen(w));
        return 0;
    }
    // -------------------------------------------------------------------------------------------- what stands for a {word}
    std::wstring nearest(const wchar_t* word) const {
        if (!now.at || now.here < 0) return {};
        const int i = book.nearest(word, now.at, now.here);
        return i < 0 ? std::wstring() : book.place(i, now.ko, true);
    }
    std::wstring oclock(float h) const {                    // "seven", "half past seven"
        static const wchar_t* const kEn[12] = {L"twelve", L"one", L"two", L"three", L"four", L"five", L"six", L"seven", L"eight", L"nine", L"ten", L"eleven"};
        const int n = int(h) % 12;
        const bool half = h - std::floor(h) >= .5f;
        if (now.ko) return count(n ? n : 12) + L" \uc2dc" + (half ? L" \ubc18" : L"");
        return (half ? L"half past " : L"") + std::wstring(kEn[n]);
    }
    static std::wstring count(int n) {                      // before a thing that is counted; ko.py count()
        static const wchar_t* const ten[10] = {L"", L"\uc5f4", L"\uc2a4\ubb3c", L"\uc11c\ub978", L"\ub9c8\ud754", L"\uc270", L"\uc608\uc21c", L"\uc77c\ud754", L"\uc5ec\ub4e0", L"\uc544\ud754"};
        if (n >= 20) return n > 99 ? std::to_wstring(n) : n == 20 ? std::wstring(L"\uc2a4\ubb34") : ten[n / 10] + count(n % 10);
        static const wchar_t* const k[20] = {L"", L"\ud55c", L"\ub450", L"\uc138", L"\ub124", L"\ub2e4\uc12f", L"\uc5ec\uc12f", L"\uc77c\uacf1", L"\uc5ec\ub35f", L"\uc544\ud649", L"\uc5f4", L"\uc5f4\ud55c", L"\uc5f4\ub450",
                                             L"\uc5f4\uc138", L"\uc5f4\ub124", L"\uc5f4\ub2e4\uc12f", L"\uc5f4\uc5ec\uc12f", L"\uc5f4\uc77c\uacf1", L"\uc5f4\uc5ec\ub35f", L"\uc5f4\uc544\ud649"};
        return n > 0 ? k[n] : L"";
    }
    std::wstring street(int i) const {
        const std::wstring full = book.place(i, now.ko), plain = book.place(i, now.ko, true);
        if (full.size() <= plain.size() + 1) return {};
        std::wstring s = now.ko ? full.substr(0, full.size() - plain.size() - 1) : full.substr(plain.size() + 1);
        for (const wchar_t* w : {L"on ", L"at ", L"in ", L"by "}) if (!s.compare(0, 3, w)) s.erase(0, 3);
        return s;
    }
    const std::wstring& slot(const std::string& name) {
        const auto it = kept.find(name);
        return it != kept.end() ? it->second : kept[name] = look_up(name);
    }
    std::wstring look_up(const std::string& s) {
        const uint32_t c = now.citizen;
        const bool ko = now.ko;
        if (s == "chippy") return nearest(L"chip shop");
        if (s == "cafe") { const auto v = nearest(L"cafe"); return v == L"a cafe table" || v == L"\uce74\ud398 \uc57c\uc678\uc11d" ? std::wstring() : v; }
        if (s == "pub") { const auto v = nearest(L"pub"); return v == L"a pub" || v == L"\uc220\uc9d1" ? std::wstring() : v; }
        if (s == "wake") return oclock(book.life(c, citizens::day_plan(now.day)).wake / 60.f);
        if (s == "off" || s == "been") {
            walkers::Line l[24];
            const int n = book.day(c, book.plan(now.day), l, 24);
            const float h = now.minute / 60.f;
            if (s == "been") {
                for (int i = n - 2; i >= 0; --i) if (l[i].purpose == walkers::ToSee && l[i + 1].from <= h && !street(l[i].place).empty()) return book.place(l[i].place, ko, true);
                return {};
            }
            if (!tags.count("now_work")) return {};
            for (int i = 0; i + 1 < n; ++i) if (l[i].purpose == walkers::ToWork && l[i].from <= h && l[i + 1].from > h) return oclock(l[i + 1].from);
            return {};
        }
        if (s == "here") return now.here >= 0 ? street(now.here) : std::wstring();
        if (s == "street") return street(book.home(c));
        if (s == "tale") return now.tale;
        if (s == "name") return book.name(c, ko);
        if (s == "first") { const auto v = book.name(c, ko); return v.substr(0, v.find(L' ')); }
        if (s == "age") return ko ? count(num[0]) : std::to_wstring(num[0]);
        if (s == "age1") return std::to_wstring(num[0] + 1);
        if (s == "a1") return !ko ? std::to_wstring(num[0] + 1) : count(num[0] + 1) + L" ";
        if (s == "sis") return book.woman(c) ? L"\uc5b8\ub2c8" : L"\ub204\ub098";
        if (s == "last") return tags.count("talking") ? m.last : std::wstring();
        if (s == "date") {
            const auto d = almanac::date(doy);
            static const wchar_t* const en[7] = {L"Monday", L"Tuesday", L"Wednesday", L"Thursday", L"Friday", L"Saturday", L"Sunday"};
            static const wchar_t* const kr[7] = {L"\uc6d4\uc694\uc77c", L"\ud654\uc694\uc77c", L"\uc218\uc694\uc77c", L"\ubaa9\uc694\uc77c", L"\uae08\uc694\uc77c", L"\ud1a0\uc694\uc77c", L"\uc77c\uc694\uc77c"};
            if (ko) return std::to_wstring(d.month) + L"\uc6d4 " + std::to_wstring(d.day) + L"\uc77c " + kr[d.weekday];
            const int k = d.day % 10;
            return std::wstring(en[d.weekday]) + L", the " + std::to_wstring(d.day) + (d.day > 10 && d.day < 14 ? L"th" : k == 1 ? L"st" : k == 2 ? L"nd" : k == 3 ? L"rd" : L"th");
        }
        if (s == "do" || s == "do2") {
            std::vector<const Doing*> some;
            for (const auto& p : pastimes) for (const auto& d : kDoings) if (p == d.pastime && !(num[0] < 14 && (p == "bets" || p == "rovers" || p == "records"))) some.push_back(&d);
            const size_t want = s == "do" ? 0 : 1;
            if (some.size() <= want) return {};
            const Doing& d = *some[(dice(c, uint32_t(now.day)) + want) % some.size()];
            return !ko ? d.en : book.manner(c) == 1 && d.formal ? d.formal : d.ko;
        }
        if (s == "work") {
            for (const auto& j : kJobs) if (title == j.title) return pick(j.title, j.at, j.n);
            return {};
        }
        if (s == "saw") return ko ? of_you(now.deed[1]) : to_you(now.deed[0]);
        if (s == "told_") return ko ? of_you(now.told[1]) : to_you(now.told[0]);
        if (s == "src") return now.teller;
        if (s == "carsrc") return now.carsrc;
        if (s == "when_") return ko ? now.deed_ago < 600 ? L"\uc544\uae4c" : now.deed_ago < 1900 ? L"\uc5b4\uc81c" : L"\uba70\uce60 \uc804\uc5d0" : now.deed_ago < 60 ? L"just now" : now.deed_ago < 600 ? L"earlier" : now.deed_ago < 1900 ? L"yesterday" : L"the other day";
        const auto it = given.find(s);                      // of the way: {place} {way} {mins}
        return it == given.end() ? std::wstring() : it->second;
    }
    std::map<std::string, std::wstring> given;
    static std::wstring to_you(const std::wstring& en) {    // "Lara rode through the market" -> "you rode through the market"
        if (en.compare(0, 5, L"Lara ")) return {};
        std::wstring s = L"you " + en.substr(5);
        if (!s.compare(0, 8, L"you was ")) s.replace(4, 3, L"were");
        else if (!s.compare(0, 7, L"you is ")) s.replace(4, 2, L"are");
        return s;
    }

    // -------------------------------------------------------------------------------------------- one line out of many
    const wchar_t* words(const Row& r) const {
        if (!now.ko) return r.en;
        if (close_ >= 0) return close_ && r.plain ? r.plain : r.ko;
        return book.manner(now.citizen) == 1 && r.formal ? r.formal : r.ko;
    }
    static bool slots_of(const wchar_t* s, std::vector<std::string>& out) {
        out.clear();
        for (; *s; ++s) if (*s == L'{') {
            std::string w;
            for (++s; *s && *s != L'}'; ++s) w += char(*s);
            if (w.size() > 3 && !w.compare(w.size() - 3, 3, "_ko")) w.resize(w.size() - 3);
            out.push_back(w);
            if (!*s) break;
        }
        return true;
    }
    std::wstring fill(const std::wstring& s) {
        std::wstring out;
        for (size_t i = 0; i < s.size(); ++i) {
            if (s[i] != L'{') { out += s[i]; continue; }
            const size_t e = s.find(L'}', i);
            std::string w;
            for (size_t k = i + 1; k < e; ++k) w += char(s[k]);
            if (w.size() > 3 && !w.compare(w.size() - 3, 3, "_ko")) w.resize(w.size() - 3);
            out += slot(w);
            i = e;
        }
        if (now.ko) particles(out);
        else for (size_t i = 0; i < out.size(); ++i)
            if ((!i || (i > 1 && out[i - 1] == L' ' && (out[i - 2] == L'.' || out[i - 2] == L'!' || out[i - 2] == L'?'))) && out[i] >= L'a' && out[i] <= L'z') out[i] = wchar_t(out[i] - 32);
        return out;
    }
    std::wstring pick(const char* key, int at, int n, bool dated = false) {      // dated: only what is so today and was not always
        if (!std::strcmp(key,"news") && num[0] >= 18 && !tags.count("visitor") && shen_news::played.load() &&
            (now.citizen + now.day) % 3 == 0 && !m.asked.count("news")) return shen_news::gossip((now.citizen & 1) != 0, now.ko); // DAGGER shen
        std::vector<std::string> need;
        const int him = hash(key) ^ int(now.citizen * 2654435761u);
        bool for_children = false;
        for (int i = at; i < at + n; ++i) for_children |= std::strstr(kRows[i].cond, "a<") != nullptr;
        for_children = for_children && num[0] < 14;
        struct One { float score; int row; std::wstring text; };
        std::vector<One> some;
        for (int i = at; i < at + n; ++i) {
            const Row& r = kRows[i];
            const wchar_t* text = words(r);
            if (!text || !all_hold(r.cond, tags, num) || (dated && !of_a_day(r.cond))) continue;
            if (tags.count("visitor") && !std::strcmp(key, "news") && !std::strstr(r.cond, "visitor")) continue;      // who came this morning has no news of the town
            bool ok = true, his = false;
            int special = 0;
            words_of(r.cond, [&](const std::string& c) {
                if (c.back() == '}') {
                    const bool without = c[0] == '!';
                    const std::string w = c.substr(without ? 2 : 1, c.size() - (without ? 3 : 2));
                    ok = ok && slot(w).empty() == without;
                } else if (c[0] != '!' && !(c[0] == 'd' || c[0] == 'h' ? c[1] == '<' || c[1] == '>' : false)) special += c[2] == '-' ? 3 : 1;
                if ((!c.compare(0, 2, "a<") && atoi(c.c_str() + 2) <= 20) || c == "school" || c == "tot") his = true;
            });
            slots_of(text, need);
            for (size_t k = 0; ok && k < need.size(); ++k) ok = !slot(need[k]).empty();
            if (!ok || (for_children && !his)) continue;
            const bool lately = std::any_of(m.lately.begin(), m.lately.end(), [&](const wchar_t* w) { return w == text || !wcscmp(w, text); });       // the same words may stand in two rows
            some.push_back({3.4f * lately - .75f * (std::min)(special, 3) + 2 * share(uint32_t(him), uint32_t(i * 31 + (n > 14 ? now.day : 0))), i, fill(text)});
        }
        std::sort(some.begin(), some.end(), [](const One& a, const One& b) { return a.score < b.score; });
        for (const One& o : some) {
            if (m.with == now.citizen && m.said.count(o.text)) continue;     // not a sentence he has said in this talk
            m.lately.push_back(words(kRows[o.row]));
            if (m.lately.size() > kKeep) m.lately.pop_front();
            return o.text;
        }
        return {};
    }
    static bool of_a_day(const char* cond) {
        bool so = false;
        words_of(cond, [&](const std::string& c) { so |= c[0] == '0' || c[0] == '1' || !c.compare(0, 2, "d<") || !c.compare(0, 2, "d>") || !c.compare(0, 3, "won") || !c.compare(0, 4, "lost") || !c.compare(0, 4, "drew"); });
        return so;
    }
    std::wstring say(const char* key) {
        const Topic* t = find_topic(key);
        const std::wstring s = t ? pick(t->key, t->at, t->n) : std::wstring();
        if (!s.empty()) m.topic = t;
        return s;
    }

    // -------------------------------------------------------------------------------------------- and what about you?
    std::wstring back(const char* key, int more = 0) {
        if (!now.panel || m.asked_back || tags.count("hurry") || tags.count("cross") || tags.count("sour") || tags.count("wary") || tags.count("low") || tags.count("pat-")) return {};
        const int often = kOften + more + (tags.count("tal+") ? 26 : 0) + (tags.count("war+") || tags.count("lonely") ? 16 : 0) - (tags.count("tal-") ? 20 : 0);
        if (int(dice(now.citizen, uint32_t(hash(key)) + uint32_t(now.day * 48 + now.minute / 30)) % 100) >= often) return {};
        for (int i = 0; i < int(sizeof kBacks / sizeof *kBacks); ++i) {
            const Back& b = kBacks[i];
            bool leads = false, had = false;
            words_of(b.after, [&](const std::string& w) { leads |= w == key || w == "*"; });
            const auto mine = m.marks.find(now.citizen);
            if (mine != m.marks.end()) for (const auto& q : mine->second) had |= q.first == b.key || q.first == std::string("-") + b.key;
            if (!leads || had || !all_hold(b.cond, tags, num)) continue;
            const auto q = pick((std::string("?") + b.key).c_str(), b.ask, b.ask_n);
            if (q.empty()) continue;
            m.asked_back = true;
            m.back = i;
            return q;
        }
        return {};
    }
    // Of somebody who is in town today on an occasion; "" if there is nobody, or she has been told.
    std::wstring hint(int often, bool favour = false) {
        if (int(dice(now.citizen, uint32_t(now.day * 48 + now.minute / 30) * 2 + favour + 77) % 100) >= often) return {};
        const double t = now.day * 1440. + now.minute;
        std::vector<std::pair<uint32_t, int>> some;
        for (int i = 0; i < now.on_n; ++i) some.push_back({dice(now.citizen, uint32_t(hash(now.on[i].id)) + uint32_t(now.day)), i});
        std::sort(some.begin(), some.end());
        for (const auto& q : some) {
            const auto& on = now.on[q.second];
            const std::string key = "hint_" + std::string(on.id, strnlen(on.id, sizeof on.id));
            const Topic* topic = find_topic(key.c_str());
            const auto it = m.hinted.find(key);
            if (!topic || (it != m.hinted.end() && t - it->second < 240 && t >= it->second) || (favour && std::strcmp(topic->act, "favour"))) continue;
            given["there"] = int(on.place) < book.places() ? street(int(on.place)) : std::wstring();
            kept.erase("there");
            const auto text = pick(topic->key, topic->at, topic->n);
            if (text.empty()) continue;
            m.hinted[key] = t;
            return text;
        }
        return {};
    }
    std::wstring remembers() {                              // another day, once
        const auto it = m.marks.find(now.citizen);
        if (it == m.marks.end() || !(tags.count("days") || tags.count("faded"))) return {};
        for (auto& q : it->second) if (q.first[0] != '-')
            for (const auto& b : kBacks) if (q.first == b.key)
                for (int i = 0; i < b.marks; ++i) {
                    const Mark& k = kMarks[b.mark + i];
                    if (q.second != k.key || !k.later_n) continue;
                    q.first = "-" + q.first;
                    return pick(k.key, k.later, k.later_n);
                }
        return {};
    }
    // The way, by what everybody knows the way to.
    std::wstring way(const std::wstring& question) {
        if (tags.count("visitor")) return say(".way_not");
        if (!now.at || now.here < 0) return {};
        const int to = book.nearest(question.c_str(), now.at, now.here);
        if (to < 0) return say(".way_not");
        const auto& a = now.at[now.here];
        const auto& b = now.at[to];
        const float dx = b.x - a.x, dz = b.z - a.z, d = std::hypot(dx, dz);
        if (d < 6 * 1024.f) return say(".way_here");
        static const struct { const wchar_t *en, *ko; const wchar_t* find; } kMarksOf[] = {
            {L"the Minster", L"\ub300\uc131\ub2f9", L"minster"}, {L"the station", L"\uae30\ucc28\uc5ed", L"station"}, {L"the pier", L"\uc794\uad50", L"pier"}, {L"the Town Hall", L"\uc2dc\uccad", L"town hall"},
            {L"the hospital", L"\uc2dc\ub9bd \ubcd1\uc6d0", L"hospital"}, {L"the ferry", L"\uc5ec\uac1d\uc120 \ubd80\ub450", L"ferry"}, {L"the power station", L"\ubc1c\uc804\uc18c", L"power station"},
            {L"the port", L"\ud56d\ub9cc", L"port"}, {L"the college", L"\uc804\ubb38\ud559\uad50", L"college"}, {L"the baths", L"\uc218\uc601\uc7a5", L"baths"}};
        float least = .56f;                                 // 32 degrees
        const wchar_t* best = nullptr;
        for (const auto& q : kMarksOf) {
            const int i = book.nearest(q.find, now.at, now.here);
            if (i < 0 || i == to) continue;
            const float qx = now.at[i].x - a.x, qz = now.at[i].z - a.z, far_ = std::hypot(qx, qz);
            if (far_ < (std::max)(12 * 1024.f, .45f * d)) continue;
            const float off = std::fabs(std::remainder(std::atan2(qx, qz) - std::atan2(dx, dz), 6.2831853f));
            if (off < least) { least = off; best = now.ko ? q.ko : q.en; }
        }
        if (!best) return {};                               // citizens.dat's own answer has the quarter of the sky
        given["way"] = now.ko ? std::wstring(best) + L" \ucabd" : L"towards " + std::wstring(best);
        given["place"] = book.place(to, now.ko, true);
        const auto st = street(to);
        given["where"] = now.ko ? st.empty() ? L"\uae08\ubc29 \ucc3e\uc544\uc694" : st + L"\uc5d0 \uc788\uc5b4\uc694" : st.empty() ? L"easy enough" : L"on " + st;
        given["mins"] = std::to_wstring((std::max)(1, int(d / 434 / 60 + .5f)));
        return say(".way");
    }
};

void open_talk(const Now& now) {
    const double t = now.day * 1440. + now.minute;
    if (m.with == now.citizen && t - m.at >= 0 && t - m.at < 25) { m.at = t; return; }
    if (m.with != ~0u) m.met[m.with] = m.at;                // the one before this
    if (m.met.size() > 400) m.met.erase(m.met.begin());
    m.with = now.citizen; m.at = t;
    m.asked.clear(); m.said.clear(); m.last.clear();
    m.back = -1; m.asked_back = m.greeted = m.told = m.deed = false; m.turns = 0;
}
}

// ---- what she did, to her face: as townsfolk/ko.py of_you()
std::wstring of_you(const std::wstring& deed) {
    static const std::wstring kHer1 = L"\ub77c\ub77c\uac00 ", kHer2 = L"\ub77c\ub77c\ub294 ";
    std::wstring s = !deed.compare(0, 4, kHer1) || !deed.compare(0, 4, kHer2) ? deed.substr(4) : std::wstring();
    while (!s.empty() && s.back() == L'.') s.pop_back();
    if (s.size() < 3 || s.back() != 0xB2E4 || s.find(L"\ub77c\ub77c") != std::wstring::npos || s.find(0xC8FD) != std::wstring::npos) return {};
    s.pop_back();
    const size_t sp = s.rfind(L' ');
    std::wstring head = sp == std::wstring::npos ? std::wstring() : s.substr(0, sp + 1), w = s.substr(sp == std::wstring::npos ? 0 : sp + 1);
    if (const size_t de = head.find(L"\ub370 "); de != std::wstring::npos)      // "..., and he got up again": not she
        for (size_t i = de + 2; i + 1 < head.size(); ++i) if (head[i + 1] == L' ' && wcschr(L"\uc740\ub294\uc774\uac00", head[i])) return {};
    if (w.empty()) return {};
    for (size_t i = 1; i + 1 < head.size(); ++i)             // "with", as one says it
        if (head[i] == 0xC640 && head[i + 1] == L' ' && head[i - 1] >= 0xAC00 && head.compare(i + 2, 2, L"\ud568\uaed8") && head.compare(i + 2, 2, L"\uac19\uc774")) head[i] = 0xB791;
    if (w == L"\uc788" || w == L"\uc5c6") return {};
    static const wchar_t* const kOwn[][2] = {{L"\ubb3c\uc5c8", L"\ubb3c\uc73c\uc168"}, {L"\ub4e4\uc5c8", L"\ub4e4\uc73c\uc168"}, {L"\uac78\uc5c8", L"\uac78\uc73c\uc168"}, {L"\uc788\uc5c8", L"\uacc4\uc168"},
                                             {L"\uba39\uc5c8", L"\ub4dc\uc168"}, {L"\ub9d0\ud588", L"\ub9d0\uc500\ud558\uc168"}, {L"\ud588", L"\ud558\uc168"}};
    for (const auto& q : kOwn) if (w == q[0]) return head + q[1];
    const wchar_t c = w.back();
    if (c < 0xAC00 || c > 0xD7A3 || (c - 0xAC00) % 28 != 20) return {};
    const auto make = [](int a, int b, int z) { return wchar_t(0xAC00 + a * 588 + b * 28 + z); };
    if (c == 0xD588) { w.pop_back(); return head + w + L"\ud558\uc168"; }
    if ((c == 0xC5C8 || c == 0xC558) && w.size() > 1) {
        w.pop_back();
        const int n = w.back() - 0xAC00, z = n % 28;
        if (z == 8) w.back() = make(n / 588, n / 28 % 21, 0);
        else if (z) w += L"\uc73c";
        return head + w + L"\uc168";
    }
    const int n = c - 0xAC00;
    int b = n / 28 % 21;
    b = b == 6 ? 20 : b == 9 ? 8 : b == 14 ? 13 : b == 10 ? 11 : b;
    w.back() = make(n / 588, b, 0);
    return head + w + L"\uc168";
}
// "[i]" and its like after a word: the first form after a consonant, the second after a vowel; any "[i...]" loses its i.
void particles(std::wstring& s) {
    for (size_t a; (a = s.find(L'[')) != std::wstring::npos;) {
        const size_t e = s.find(L']', a);
        if (e == std::wstring::npos) return;
        wchar_t w[32]{};
        if (e-a > 32) return;
        std::copy_n(s.data()+a+1, e-a-1, w);
        particle(s.data(), a, w);
        s.replace(a, e-a+1, w);
    }
}
int saturday(int doy) {
    if (almanac::date(doy).weekday != 5 || (doy > 130 && doy < 220) || doy == 122 || doy == 136 || doy == 248) return 0;
    const float r = share(uint32_t(doy), 0x20u);
    return r < (doy > 220 && doy < 320 ? .2f : .36f) ? 1 : r < .72f ? -1 : 0;
}
int topics() { return int(sizeof kTopics / sizeof *kTopics); }
const char* topic_key(int i) { return kTopics[i].key; }
void forget() { m = Memory(); gave.clear(); }
namespace {
constexpr uint32_t kTail = 0x314C4D53, kCarTail = 0x31434D53;                   // "SML1", "SMC1"
struct Kept { uint32_t citizen; int32_t back, mark; uint32_t said; };           // said: he has come back to it
struct KeptCar { uint32_t citizen; float before, last, spoke; };                // the first of them, citizen ~0: aloud[3]
}
void save(std::vector<uint8_t>& out) {
    std::vector<Kept> all;
    for (const auto& who : m.marks) for (const auto& q : who.second) {
        const bool said = q.first[0] == '-';
        if (all.size() < 4000) all.push_back({who.first, hash(q.first.c_str() + said), hash(q.second.c_str()), said ? 1u : 0u});
    }
    const uint32_t tail[2] = {kTail, uint32_t(all.size() * sizeof(Kept))};
    const auto add = [&](const void* p, size_t n) { const uint8_t* b = static_cast<const uint8_t*>(p); out.insert(out.end(), b, b + n); };
    if (!m.car.empty()) {
        std::vector<KeptCar> cars(1, KeptCar{~0u, m.aloud[0], m.aloud[1], m.aloud[2]});
        for (const auto& w : m.car) cars.push_back({w.first, w.second.before, w.second.last, w.second.spoke});
        const uint32_t end[2] = {kCarTail, uint32_t(cars.size() * sizeof(KeptCar))};
        add(cars.data(), end[1]);
        add(end, sizeof end);
    }
    add(all.data(), tail[1]);
    add(tail, sizeof tail);
}
size_t load(const uint8_t* bytes, size_t n) {
    uint32_t tail[2] = {};
    m.marks.clear();
    m.car.clear();
    std::fill(m.aloud, m.aloud + 3, -1.f);
    if (n < sizeof tail) return n;
    std::memcpy(tail, bytes + n - sizeof tail, sizeof tail);
    if (tail[0] != kTail || tail[1] % sizeof(Kept) || tail[1] > n - sizeof tail) return n;
    size_t rest = n - sizeof tail - tail[1];
    for (size_t at = rest; at < rest + tail[1]; at += sizeof(Kept)) {
        Kept k;
        std::memcpy(&k, bytes + at, sizeof k);
        for (const auto& b : kBacks) if (hash(b.key) == k.back)
            for (int i = 0; i < b.marks; ++i) if (hash(kMarks[b.mark + i].key) == k.mark && m.marks[k.citizen].size() < 3)
                m.marks[k.citizen].push_back({(k.said ? "-" : "") + std::string(b.key), kMarks[b.mark + i].key});
    }
    if (rest < sizeof tail) return rest;
    std::memcpy(tail, bytes + rest - sizeof tail, sizeof tail);
    if (tail[0] != kCarTail || tail[1] % sizeof(KeptCar) || tail[1] > rest - sizeof tail) return rest;
    rest -= sizeof tail + tail[1];
    for (size_t at = rest; at < rest + tail[1]; at += sizeof(KeptCar)) {
        KeptCar k;
        std::memcpy(&k, bytes + at, sizeof k);
        if (k.citizen == ~0u) { m.aloud[0] = k.before; m.aloud[1] = k.last; m.aloud[2] = k.spoke; }
        else if (m.car.size() < 1500) m.car[k.citizen] = {k.before, k.last, k.spoke};
    }
    return rest;
}
bool waits(uint32_t citizen) { return m.back >= 0 && m.with == citizen; }
const char* matched(const std::wstring& question, bool ko, bool& plain) {
    const Topic* t = match(question, ko, plain);
    return t ? t->key : "";
}
bool holds(const char* conditions, const std::vector<std::string>& tags, int age, int doy, int hour, int date) {
    const int num[4] = {age, doy, hour, date};
    return all_hold(conditions, Tags(tags.begin(), tags.end()), num);
}
std::wstring line(const citizens::Citizens& book, const Now& now, const char* topic) {
    Talker t(book, now);
    return t.say(topic);
}

std::vector<std::wstring> rows(const citizens::Citizens& book, const Now& now) {
    std::vector<std::wstring> out;
    if (now.citizen >= uint32_t(book.citizens())) return out;
    open_talk(now);
    if (m.back >= 0) {
        const Back& b = kBacks[m.back];
        for (int i = 0; i < b.marks; ++i) out.push_back(now.ko ? kMarks[b.mark + i].ko : kMarks[b.mark + i].en);
        return out;
    }
    if (!now.waiting_together) return out;
    Talker t(book, now);
    struct One { float score; int i; };
    std::vector<One> some;
    const int n = int(sizeof kQuestions / sizeof *kQuestions);
    for (int i = 0; i < n; ++i) {
        const Question& q = kQuestions[i];
        // An idle moment allows the weather, the queue, or the town they are in.
        static const char* common[] = {"bus","train","fine_day","rainy","sky_why","hot","town_like","famous_for","where_go","where_eat"};
        if (std::none_of(std::begin(common),std::end(common),[&](const char* key){return !std::strcmp(q.key,key);})) continue;
        const bool child = std::strstr(q.cond, "a<1") != nullptr;
        if (m.asked.count(q.key) || (now.ko && t.num[0] < 16 && !child) || !all_hold(q.cond, t.tags, t.num)) continue;
        int special = 0;
        words_of(q.cond, [&](const std::string& c) { special += c[0] != '!' && !(c[1] == '<' || c[1] == '>'); });
        const bool shown = std::find(m.shown.begin(), m.shown.end(), i) != m.shown.end();
        some.push_back({2.6f * shown - .55f * (std::min)(special, 2) + 1.5f * share(now.citizen ^ 0x5a5a, uint32_t(i * 131 + now.minute / 20 + m.turns * 7)), i});
    }
    std::sort(some.begin(), some.end(), [](const One& a, const One& b) { return a.score < b.score; });
    for (const One& o : some) {
        const Question& q = kQuestions[o.i];
        bool twice = false;                                 // one of a kind: the same thing asked of a child and of a man
        for (const One& p : some) { if (p.i == o.i) break; twice |= !std::strcmp(kQuestions[p.i].key, q.key); }
        if (twice) continue;
        out.push_back(now.ko ? q.ko : q.en);
        m.shown.push_back(o.i);
        if (m.shown.size() > 24) m.shown.pop_front();
        if (out.size() == 3) break;
    }
    return out;
}

// ------------------------------------------------------------------------------------------------ two of the town
namespace {
// Which of two people of ages a and b leaves out the -yo when they speak Korean to each other: small.py plainly().
void plainly(const std::string& two, int a, int b, bool old, bool& low_a, bool& low_b) {
    const int d = a - b;
    low_a = low_b = false;
    if (two == "spouse" || two == "sibling" || two == "sweet" || (two == "cool" && old) || (two == "friend" && std::abs(d) < 5)) low_a = low_b = true;
    else if (two == "parent") low_a = true;
    else if (two == "kin") { low_a = d >= -8; low_b = d <= 8; }
    else if ((two == "friend" && old) || two == "work") { low_a = d >= (old ? 5 : 20); low_b = -d >= (old ? 5 : 20); }
    else { low_a = a > 64 && b < 35; low_b = b > 64 && a < 35; }
}
// What she did as he tells it to somebody else; "" if it was not she, or it was done to him.
std::wstring third(const std::wstring* deed, const Now& now, const citizens::Citizens& book, bool ko) {
    if (deed[0].compare(0, 5, L"Lara ") || of_you(deed[1]).empty()) return {};
    const auto name = book.name(now.citizen, true);
    if (deed[1].find(name.substr(0, name.find(L' '))) != std::wstring::npos) return {};
    std::wstring s = ko ? deed[1].substr(4) : deed[0].substr(5);
    while (!s.empty() && s.back() == L'.') s.pop_back();
    if (ko) s.pop_back();
    return (ko ? now.knows > 1 ? L"\ud06c\ub85c\ud504\ud2b8 \uc528\uac00 " : L"\uc6ec \uc5ec\uc790\uac00 " : now.knows > 1 ? L"Miss Croft " : L"Some woman ") + s;
}
}
std::vector<std::pair<uint32_t, std::wstring>> pair(const citizens::Citizens& book, const Now& first, const Now& second) {
    std::vector<std::pair<uint32_t, std::wstring>> out;
    const Now *a = &first, *b = &second;
    if (a->citizen >= uint32_t(book.citizens()) || b->citizen >= uint32_t(book.citizens()) || (std::min)(book.age(a->citizen), book.age(b->citizen)) < 14) return out;
    const int doy = citizens::day_of_year(a->day);
    static const char* const kOrder[] = {"spouse", "cool", "parent", "child", "sibling", "kin", "sweet", "friend", "work", "next"};
    bool is[10] = {}, old = false;
    int n = 0;
    const uint64_t* f = book.between(a->citizen, b->citizen, n);
    for (int i = 0; i < n; ++i) {
        if (!book.holds(f[i], doy)) continue;
        const auto x = citizens::fact(f[i]);
        if (x.rel >= citizens::RCount) continue;
        for (int k = 0; k < 10; ++k) is[k] |= !std::strcmp(kTwo[x.rel].tag, kOrder[k]);
        old |= x.rel == citizens::RBestFriendOf || x.rel == citizens::RHasForBestFriend || x.rel == citizens::RSchoolWith;
    }
    is[7] |= book.has(a->citizen, b->citizen, citizens::RFriendOf, doy);
    old |= is[2] || is[3] || is[4] || is[5];
    std::string two = "known";
    for (int k = 9; k >= 0; --k) if (is[k]) two = kOrder[k];
    if (two == "child") { std::swap(a, b); two = "parent"; }
    Talker t(book, *a);
    t.tags.insert(two);
    t.tags.insert("grown");
    if (b->knows == 3) t.tags.insert("knowsher");
    bool low[2];
    plainly(two, book.age(a->citizen), book.age(b->citizen), old, low[0], low[1]);
    t.close_ = low[0];
    const int num[4] = {(std::min)(book.age(a->citizen), book.age(b->citizen)), t.num[1], t.num[2], t.num[3]};
    // What the slots stand for, looked up when an exchange asks for them.
    std::map<std::string, std::wstring> full;
    const auto fill = [&](const std::string& s) -> const std::wstring& {
        const auto it = full.find(s);
        if (it != full.end()) return it->second;
        std::wstring v;
        if (s == "news") { const Topic* q = find_topic("news"); v = t.pick(q->key, q->at, q->n, true); }
        else if (s == "hint") {
            for (int i = 0; i < a->on_n && v.empty(); ++i) {
                const auto& on = a->on[(i + int(dice(a->citizen, uint32_t(a->day)) % 16)) % a->on_n];
                const Topic* q = find_topic(("hint_" + std::string(on.id, strnlen(on.id, sizeof on.id))).c_str());
                if (!q) continue;
                t.given["there"] = int(on.place) < book.places() ? t.street(int(on.place)) : std::wstring();
                t.kept.erase("there");
                const bool knows = t.tags.erase("knowsher") > 0;        // what is said of her house is said to her
                v = t.pick(q->key, q->at, q->n);
                if (knows) t.tags.insert("knowsher");
            }
        }
        else if (s == "did") { v = third(a->deed, *a, book, a->ko); if (!v.empty() && a->ko) v += low[0] ? L"\uc5b4" : L"\uc5b4\uc694"; }
        else if (s == "did_") v = third(a->told, *a, book, a->ko);
        else if (s == "carsrc") { if (a->carfrom != b->citizen) v = a->carsrc; }          // not to his own face
        else if (book.home(a->citizen) != book.home(b->citizen) && !(low[0] && a->ko)) {      // his own lines stand there politely only
            v = s == "issue" ? book.issue(a->citizen, a->day, a->ko) : book.stage(a->citizen, a->day, a->ko) ? std::wstring() : book.say(a->citizen, citizens::Decide, a->ko);
            if (s == "decide" && v == book.say(a->citizen, citizens::Closed, a->ko)) v.clear();
            const size_t most = a->ko ? 90 : 170;           // as much of it as one says in one breath
            if (v.size() > most) {
                size_t end = 0;
                for (size_t i = 8; i + 1 < most; ++i) if ((v[i] == L'.' || v[i] == L'!' || v[i] == L'?') && v[i + 1] == L' ') end = i + 1;
                v.resize(end);
            }
        }
        return full[s] = v;
    };
    std::vector<std::pair<float, int>> some;
    for (int i = 0; i < int(sizeof kExchanges / sizeof *kExchanges); ++i) {
        const Exchange& x = kExchanges[i];
        // No exchange from age, company or the hour alone. Require news,
        // a real matter, a visible thing, shared weather or today's plan;
        // or a life in common: the back door is matter enough for man and wife.
        bool cause=false;
        words_of(x.cond,[&](const std::string& tag){
            if(tag.empty() || tag[0]=='!')return;
            if(two!="known" && tag==two)cause=true;
            if(tag.front()=='{' || !tag.compare(0,4,"now_") || !tag.compare(0,4,"did_") ||
               !tag.compare(0,3,"to_") || tag=="rain" || tag=="snow" || tag=="fog" ||
               tag=="car_saw" || tag=="won" || tag=="lost" || tag=="payday")cause=true;
        });
        if(!cause)continue;
        if(std::strstr(x.cond,"{issue}") && (two=="known" || !a->state || minds::why_kind(a->state->why)!=minds::WhyMatter))continue;
        if (!all_hold(x.cond, t.tags, num) || (two == "cool" && !std::strstr(x.cond, "cool"))) continue;
        int special = 0;
        words_of(x.cond, [&](const std::string& c) { special += c.back() == '}' ? 2 : c != "grown" && c[0] != '!' && !(c[1] == '<' || c[1] == '>'); });
        const bool lately = std::find(m.heard.begin(), m.heard.end(), i) != m.heard.end();
        some.push_back({3.4f * lately - .6f * (std::min)(special, 3) + 2 * share(a->citizen * 7 ^ b->citizen, uint32_t(i * 131 + a->day * 16 + a->minute / 90)), i});
    }
    std::sort(some.begin(), some.end());
    for (const auto& q : some) {
        const Exchange& x = kExchanges[q.second];
        bool ok = true;
        words_of(x.cond, [&](const std::string& c) { if (c.back() == '}') ok = ok && !fill(c.substr(1, c.size() - 2)).empty(); });
        if (!ok) continue;
        for (int i = x.at; i < x.at + x.n; ++i) {
            const Line2& l = kPairLines[i];
            const std::wstring raw = !a->ko ? l.en : low[l.who] && l.plain ? l.plain : l.ko;
            std::wstring s;
            for (size_t k = 0; k < raw.size(); ++k) {
                if (raw[k] != L'{') { s += raw[k]; continue; }
                std::string name;
                while (raw[++k] != L'}') name += char(raw[k]);
                s += fill(name);
            }
            if (a->ko) particles(s);
            out.push_back({l.who ? b->citizen : a->citizen, s});
        }
        m.heard.push_back(q.second);
        if (m.heard.size() > 24) m.heard.pop_front();
        return out;
    }
    return out;
}

// ------------------------------------------------------------------------------------------------ a touch in passing
std::wstring touch(const citizens::Citizens& book, const Now& now, const char* key, int times, double seconds) {
    const Topic* t = now.citizen < uint32_t(book.citizens()) ? find_topic(key) : nullptr;
    if (!t) return {};
    const int often = !std::strcmp(key, "touch_into") || !std::strcmp(key, "touch_dropped") ? 100 : !std::strcmp(key, "touch_behind") ? 50 : 34;
    // In the market it comes several times a second: twenty seconds of quiet then; who is run into has his say after three.
    if (seconds >= m.touched_at && seconds - m.touched_at < (often == 100 ? 3 : 20)) return {};
    const uint32_t turn = ++m.touches;
    if (int(dice(now.citizen, turn * 2) % 100) >= often) return {};
    Talker who(book, now);
    if (times > 2) who.put("again");
    if (times > 5 || (times > 2 && who.tags.count("sour"))) who.put("fedup");
    const bool child = who.num[0] < 14;
    float best = 1e9f;
    std::wstring text;
    for (int i = t->at; i < t->at + t->n; ++i) {
        const Row& r = kRows[i];
        if (!all_hold(r.cond, who.tags, who.num) || (child && !std::strstr(r.cond, "a<"))) continue;
        const std::wstring line = who.words(r);
        const auto said = m.touched.find(line);
        if (said != m.touched.end() && seconds - said->second < 600) continue;
        int special = 0;
        words_of(r.cond, [&](const std::string& c) { special += c[0] != '!' && c != "a<14"; });
        const float score = 2 * share(now.citizen ^ turn, uint32_t(i)) - .6f * (std::min)(special, 2);
        if (score < best) { best = score; text = line; }
    }
    if (!text.empty()) { m.touched[text] = seconds; m.touched_at = seconds; }
    return text;
}

// ------------------------------------------------------------------------------------------------ her open car
void car_seen(uint32_t citizen, double minute) {
    const float t = float(minute);
    if (m.car.size() > 1400 && !m.car.count(citizen)) {     // whoever saw it longest ago and never said a word forgets it
        auto least = m.car.end();
        for (auto i = m.car.begin(); i != m.car.end(); ++i) if (i->second.spoke < 0 && (least == m.car.end() || i->second.last < least->second.last)) least = i;
        if (least == m.car.end()) return;
        m.car.erase(least);
    }
    auto& w = m.car[citizen];
    if (w.last >= 0 && (t - w.last > kSitting || t < w.last)) w.before = w.last;
    w.last = t;
}
bool car_known(uint32_t citizen, double) { const auto i = m.car.find(citizen); return i != m.car.end() && i->second.last >= 0; }
uint8_t car_bits(uint32_t citizen, double minute) {
    const auto i = m.car.find(citizen);
    if (i == m.car.end()) return 0;
    const auto& w = i->second;
    const auto then = [&](float at) { return at >= 0 && minute - at > kSitting && minute - at < 60 * 1440; };
    return uint8_t((then(w.before) || then(w.last) ? 1 : 0) | (then(w.spoke) ? 2 : 0));
}
uint8_t car_talk(double minute) {
    int k = 0;
    for (int i = 0; i < 3; ++i) if (m.aloud[i] >= 0 && minute - m.aloud[i] > 60 && minute - m.aloud[i] < 5 * 1440) k |= 1 << i;
    return uint8_t(k);
}
const char* car_role(const citizens::Citizens& book, uint32_t citizen, bool stands, bool idles, float& eager) {
    eager = 0;
    if (citizen >= uint32_t(book.citizens())) return "";
    const int age = book.age(citizen);
    if (age < 5) return "";
    std::string title;
    bool cars = false, visitor = false;
    words_of(book.ways(citizen), [&](const std::string& w) { if (!w.compare(0, 6, "title=")) title = w.substr(6); cars |= w == "h_car"; visitor |= w == "visitor"; });
    eager = 3;
    if (age < 18) { eager = age < 14 ? 2.6f : 1.6f; return "car_boys"; }
    if (idles && (title == "mechanic" || title == "bus_mechanic" || title == "lifeboat")) return "car_ear";
    if (stands && (title == "constable" || title == "sergeant")) return "car_law";
    if (stands && cars && !visitor && age > 24 && age < 72 && title != "mechanic" && title != "bus_mechanic" && title != "lifeboat" && book.body(citizen).purse >= 3) return "car_rival";
    if (age > 60) { eager = cars ? 2.6f : 2; return "car_year"; }
    eager = cars ? 1.6f : 1;
    return stands ? "car_kerb" : "car_pass";
}
uint32_t car_teller(const citizens::Citizens& book, uint32_t citizen, int day, double minute) {
    if (car_known(citizen, minute) || citizen >= uint32_t(book.citizens())) return ~0u;
    const int doy = citizens::day_of_year(day);
    uint32_t best = ~0u;
    int least = 99;
    for (const auto& w : m.car) {
        if (w.first == citizen || w.first >= uint32_t(book.citizens()) || w.second.last < 0 || minute - w.second.last < 60 || minute - w.second.last > 20 * 1440) continue;
        int n = 0;
        const uint64_t* f = book.between(citizen, w.first, n);
        for (int i = 0; i < n; ++i) {
            if (!book.holds(f[i], doy)) continue;
            const auto x = citizens::fact(f[i]);
            if (x.rel >= citizens::RCount) continue;
            static const char* const kClose[] = {"spouse", "parent", "child", "sibling", "sweet", "friend", "kin", "work", "next"};
            for (int k = 0; k < 9 && k < least; ++k) if (!std::strcmp(kTwo[x.rel].tag, kClose[k])) { least = k; best = w.first; }
        }
    }
    return best;
}
std::wstring car(const citizens::Citizens& book, const Now& now, const char* key) {
    const Topic* topic = now.citizen < uint32_t(book.citizens()) ? find_topic(key) : nullptr;
    if (!topic) return {};
    const double t = now.day * 1440. + now.minute;
    const auto i = m.car.find(now.citizen);
    const bool horn = !std::strcmp(key, "car_horn");        // to that anybody has something to say, any time
    if (!horn && i != m.car.end() && i->second.spoke >= 0 && t >= i->second.spoke && t - i->second.spoke < 1200) return {};
    Talker who(book, now);
    const auto text = who.pick(topic->key, topic->at, topic->n);
    if (text.empty()) return text;
    if (!horn) m.car[now.citizen].spoke = float(t);
    static const char* const kAloud[3] = {"car_ear", "car_law", "car_rival"};
    for (int k = 0; k < 3; ++k) if (!std::strcmp(key, kAloud[k])) m.aloud[k] = float(t);
    return text;
}

// ------------------------------------------------------------------------------------------------ how he says it
namespace {
// thought.py TONES and GESTURE: while he speaks, while she does, how he stands, his face.
struct Tone { const char* name; uint8_t talk, hear, manner, mien; };
constexpr Tone kTones[] = {
    {"plain", city::ActTalk, city::ActListen, city::MannerPlain, city::MienPlain}, {"warm", city::ActTalkRelaxed, city::ActHearRelaxed, city::MannerPlain, city::MienFondness},
    {"merry", city::ActTalkExcited, city::ActHearExcited, city::MannerMerry, city::MienJoy}, {"dry", city::ActTalkSure, city::ActHearRelaxed, city::MannerPlain, city::MienThought},
    {"curt", city::ActTalkSure, city::ActHearSure, city::MannerBrisk, city::MienPlain}, {"cross", city::ActTalkAngry, city::ActHearAngry, city::MannerCross, city::MienAnger},
    {"low", city::ActTalkSad, city::ActHearSad, city::MannerLow, city::MienSorrow}, {"nervous", city::ActTalkNervous, city::ActHearNervous, city::MannerNervous, city::MienFear},
    {"proud", city::ActTalkSure, city::ActHearSure, city::MannerPlain, city::MienPride}, {"tender", city::ActTalkRelaxed, city::ActHearSad, city::MannerLow, city::MienFondness}};
struct Gesture { const char* name; uint8_t act, look; };
constexpr Gesture kGestures[] = {{"yes", city::ActYes, minds::LookLara}, {"no", city::ActNo, minds::LookAway}, {"shrug", city::ActShrug, minds::LookLara}, {"think", city::ActThink, minds::LookDown}, {"look_round", city::ActLookRound, minds::LookBack},
                                 {"look_away", city::ActThink, minds::LookAway}, {"point", city::ActPoint, minds::LookAhead}, {"wave", city::ActWave, minds::LookLara}, {"up", city::ActLookUp, minds::LookUp}, {"time", city::ActWatch, minds::LookDown}, {"listen", city::ActListen, minds::LookLara}};

thought::Shown how(const citizens::Citizens& book, const Now& now, const wchar_t* question, const std::wstring& text) {
    const Talker t(book, now);
    const auto has = [&](const char* w) { return t.tags.count(w) != 0; };
    const uint8_t* tr = book.temper(now.citizen);
    // prepared.py tone(): how he is before anything is said
    const char* own = has("sour") || has("cross") ? "curt" : has("tired") || has("low") ? "low" : !tr ? "plain" : tr[4] >= 64 ? "dry" : tr[2] >= 64 || has("friend") ? "warm" : tr[3] <= 34 ? "curt" : "plain";
    const char *tone = own, *act = "";
    const bool set = !std::strcmp(own, "curt") || !std::strcmp(own, "low");
    const Topic* top = text.empty() ? nullptr : m.topic;
    if (top && top->tone[0] && !set) tone = top->tone;
    const uint32_t turn = dice(now.citizen, uint32_t(m.turns * 97 + now.minute));
    switch (citizens::topic(question)) {                    // prepared.py common()
    case citizens::AskHello: act = has("sour") ? "" : has("friend") ? "wave" : "yes"; if (!set && !top) tone = "warm"; break;
    case citizens::AskBye: act = "wave"; break;
    case citizens::AskThanks: case citizens::AskName: act = "yes"; break;
    case citizens::AskWay: act = "point"; break;
    case citizens::AskTime: act = "time"; break;
    case citizens::AskHeard: act = "look_round"; if (!set) tone = "dry"; break;
    case citizens::AskPast: act = "think"; if (!set) tone = "warm"; break;
    case citizens::AskLara: act = "think"; break;
    case citizens::AskLike: if (!set) tone = "merry"; break;
    default: break;
    }
    if (!*act && top && turn % 3) act = top->act;
    const Tone* say = kTones;
    for (const auto& q : kTones) if (!std::strcmp(q.name, tone)) say = &q;
    thought::Shown s{};
    s.serial = 1; s.citizen = now.citizen;
    s.act = say->talk; s.then = s.hear = say->hear; s.manner = say->manner; s.mien = say->mien;
    s.felt = uint8_t(!std::strcmp(tone, "plain") || !std::strcmp(tone, "curt") ? 110 : 150);
    s.look = minds::LookLara;
    for (const auto& g : kGestures) if (!std::strcmp(g.name, act)) { s.then = g.act; s.look = g.look; }
    if (now.state && now.state->mood == minds::Tipsy) s.manner = city::MannerDrunk;
    else if (say->manner == city::MannerPlain && t.num[0] > 74) s.manner = city::MannerOld;
    if (!text.empty() && text[0] == L'(') { s.act = std::strcmp(act, "wave") ? city::ActNod : city::ActWave; s.then = s.hear; }     // without a word
    s.source = 1;
    s.voice[0] = 100; s.voice[2] = 100; s.voice[3] = 250;
    return s;
}
}
const thought::Shown& shown() { return m.face; }

// ------------------------------------------------------------------------------------------------ the guests of the occasions
namespace {
// The words of a question that say what it is about: in small letters, without what stands in every question. Korean: a word up to its ending.
std::vector<std::wstring> content(const std::wstring& text, bool ko) {
    static const wchar_t* const kEn[] = {L"what", L"whats", L"which", L"when", L"where", L"that", L"this", L"there", L"have", L"does", L"your", L"youre", L"with", L"about", L"would", L"could", L"should", L"tell", L"from", L"they", L"them", L"then", L"like", L"ever",
        L"been", L"will", L"here", L"some", L"much", L"many", L"just", L"really", L"please", L"want", L"know", L"think"};
    static const wchar_t* const kKo[] = {L"\ubb50", L"\ubb58", L"\ubb54", L"\ubb34\uc2a8", L"\ubb34\uc5c7", L"\uc5b4\ub514", L"\uc5b4\ub5bb", L"\uc5b4\ub5a4", L"\uc5b4\ub290", L"\uc5b4\ub54c", L"\uc65c", L"\ub204\uac00", L"\ub204\uad6c", L"\uc5b8\uc81c", L"\uc5ec\uae30",
        L"\uac70\uae30", L"\uc800\uae30", L"\uadf8\uac70", L"\uadf8\uac74", L"\uc774\uac70", L"\uc774\uac74", L"\uc800\uac74", L"\uc800\uac70", L"\uadf8\ub7f0", L"\uc774\ub7f0", L"\uadf8\ub0e5", L"\uacc4\uc138", L"\uacc4\uc2e0", L"\uc788\uc5b4", L"\uc788\ub098", L"\ud558\uc138", L"\ud558\uace0", L"\ud558\ub294", L"\ud574\uc694", L"\ub3fc\uc694",
        L"\ub410\uc5b4", L"\ud588\uc5b4", L"\uc5c6\uc5b4", L"\uc88b\uc544", L"\uac70\uc608", L"\uc81c\uac00", L"\uc800\ub294", L"\ub9ce\uc774", L"\uc880", L"\uc694\uc998", L"\uc9c4\uc9dc", L"\uc815\ub9d0", L"\ud558\ub098", L"\uac83", L"\uac8c", L"\uac74", L"\uac70", L"\ub610", L"\ub354"};
    std::vector<std::wstring> out;
    std::wstring w;
    const auto end = [&] {
        if (ko ? !w.empty() : w.size() > 3 || w == L"gun" || w == L"rig" || w == L"rat" || w == L"hat") {
            bool plain = false;
            if (ko) for (const auto* k : kKo) plain |= !w.compare(0, wcslen(k), k) && (wcslen(k) > 1 || w.size() < 3);
            else for (const auto* k : kEn) plain |= w == k;
            if (!plain) out.push_back(w);
        }
        w.clear();
    };
    for (wchar_t c : text) {
        if (c >= L'A' && c <= L'Z') c = wchar_t(c + 32);
        if ((c >= L'a' && c <= L'z') || (c >= L'0' && c <= L'9') || (c >= 0xAC00 && c <= 0xD7A3)) w += c;
        else if (c != L'\'' && c != 0x2019) end();
    }
    end();
    return out;
}
bool alike(const std::wstring& a, const std::wstring& b, bool ko) {
    size_t n = 0;
    while (n < a.size() && n < b.size() && a[n] == b[n]) ++n;
    if (!ko) return n >= 4 || (n == a.size() && n == b.size());
    if (n >= 2) return true;
    static const wchar_t kEnds[] = L"\uac00\uac83\uac74\uac8c\uace0\uacfc\ub098\ub2c8\ub2e4\ub294\ub124\uc9c0\uc8e0\ub3c4\ub4e4\ub77c\ub7ec\ub824\ub85c\ub791\ub97c\ub9cc\uba70\uba74\uc11c\uc138\uc168\uc2dc\uc544\uc5b4\uc5c8\uc558\uc5d0\uc640\uc694\uc73c\uc740\uc744\uc758\uc774\ub358\uc600";
    const auto ends = [&](const std::wstring& s) { return s.size() == 1 || wcschr(kEnds, s[1]); };
    return n == 1 && ends(a) && ends(b);
}
const Guest* guest_of(const char* npc) {
    for (const auto& g : kGuests) if (!std::strcmp(g.npc, npc)) return &g;
    return nullptr;
}
}
namespace {
// What a question to a guest is about, by the kinds of small_guests.txt.
const char* guest_kind(const std::wstring& question, bool ko) {
    bool plain = false;
    const Topic* top = match(question, ko, plain);
    const std::string key = top && plain ? top->key : "";
    const auto w = content(question, ko);
    const bool her = std::any_of(w.begin(), w.end(), [&](const std::wstring& z) { return !z.compare(0, 2, L"\ub77c\ub77c") || !z.compare(0, 4, L"\ud06c\ub85c\ud504\ud2b8") || z == L"lara" || z == L"croft"; });
    switch (citizens::topic(question.c_str())) {
    case citizens::AskName: return "name";
    case citizens::AskWork: case citizens::AskDoing: return "doing";
    case citizens::AskHome: case citizens::AskFamily: case citizens::AskAge: case citizens::AskPast: case citizens::AskLike: return "life";
    case citizens::AskLara: return "lara";
    case citizens::AskThanks: return "thanks";
    case citizens::AskHello: return "hello";
    default: return her || key == "how_met" || key == "seen_you" ? "lara" : "any";
    }
}
}
bool guest_talks(const char* npc) { return guest_of(npc) != nullptr; }
int guest_row(const std::wstring& question, const std::vector<std::pair<std::wstring, std::wstring>>& rows, bool ko) {
    const auto q = content(question, ko);
    if (q.empty()) return -1;
    for (int pass = 0; pass < 2; ++pass) {                  // what she can ask him; then, unless it is one of the things everybody is asked, what he says
        if (pass && std::strcmp(guest_kind(question, ko), "any")) return -1;
        float best = 0;
        int which = -1;
        for (int i = 0; i < int(rows.size()); ++i) {
            const auto ask = content(rows[size_t(i)].first, ko), says = content(rows[size_t(i)].second, ko);
            float hit = 0;
            for (const auto& w : q) {
                const auto same = [&](const std::wstring& z) { return alike(w, z, ko); };
                hit += std::any_of(ask.begin(), ask.end(), same) ? 1.f : pass && std::any_of(says.begin(), says.end(), same) ? .8f : 0;
            }
            const float s = hit / float(q.size());
            if (s > best) { best = s; which = i; }
        }
        if (best >= .5f) return which;
    }
    return -1;
}
std::wstring guest_answer(const char* npc, const std::wstring& question, bool ko) {
    const Guest* g = guest_of(npc);
    if (!g) return {};
    const char* kind = guest_kind(question, ko);
    const auto find = [&](const Guest& from) {
        std::vector<int> some;
        for (int i = from.at; i < from.at + from.n; ++i) if (!std::strcmp(kSaid[i].kind, kind)) some.push_back(i);
        return some;
    };
    auto some = find(*g);
    if (some.empty()) for (const auto& all : kGuests) if (all.npc[0] == '*' && !std::strcmp(all.how, g->how)) some = find(all);
    if (some.empty()) return {};
    auto& had = gave[npc];
    const uint32_t start = dice(uint32_t(hash(npc)), uint32_t(had.size() / some.size()));
    int pick = some[start % some.size()];
    for (size_t i = 0; i < some.size(); ++i) {              // one after the other, and not the same twice running
        const int c = some[(start + i) % some.size()];
        if (std::count(had.begin(), had.end(), c) < std::count(had.begin(), had.end(), pick)) pick = c;
    }
    had.push_back(pick);
    if (had.size() > 60) had.erase(had.begin(), had.begin() + 30);
    return ko ? kSaid[pick].ko : kSaid[pick].en;
}

namespace {
std::wstring says(const citizens::Citizens& book, const Now& now, const wchar_t* question, int& deep);
}
std::wstring answer(const citizens::Citizens& book, const Now& now, const wchar_t* question, int& deep) {
    m.face = {};
    if (now.citizen >= uint32_t(book.citizens())) return {};
    m.topic = nullptr;
    const auto text = says(book, now, question, deep);
    m.face = how(book, now, question, text);
    return text;
}
namespace {
std::wstring says(const citizens::Citizens& book, const Now& now, const wchar_t* question, int& deep) {
    open_talk(now);
    std::wstring text;
    std::string key;
    const auto done = [&](std::wstring s) {
        if (s.empty()) return s;
        ++m.turns;
        if (!key.empty()) m.asked.insert(key);
        m.said.insert(s);
        m.last = s;
        return s;
    };
    if (m.back >= 0) {                                      // he had asked her something
        const Back& b = kBacks[m.back];
        m.back = -1;
        for (int i = 0; i < b.marks; ++i) {
            const Mark& k = kMarks[b.mark + i];
            if (bare(question, now.ko) != bare(now.ko ? k.ko : k.en, now.ko)) continue;
            auto& mine = m.marks[now.citizen];
            if (mine.size() < 3) mine.push_back({b.key, k.key});
            Talker t(book, now);
            return done(t.pick(k.key, k.then, k.many));
        }
    }
    citizens::Topic what = citizens::topic(question);
    bool plain = false;
    const Topic* top = match(question, now.ko, plain);
    if (top && plain && (what == citizens::AskHello || what == citizens::AskBye || what == citizens::AskThanks)) what = citizens::NoTopic;      // "what are t-hey like"
    Talker t(book, now);
    // Where something is: the way there, unless it is the thing itself that is asked after.
    const bool toilet = top && !std::strcmp(top->key, "toilet");
    if (what == citizens::AskWay && !toilet) {
        text = t.way(question);
        key = "way";
        return done(text);
    }
    switch (what) {
    case citizens::AskBye: key = "bye"; return done(t.say("farewell"));
    case citizens::AskThanks: key = "thanks"; return done(t.say("you_thank"));
    case citizens::AskHello: {
        key = "hello";
        if (m.greeted) return done(t.say("greet_again"));
        m.greeted = true;
        auto& met = m.meets[now.citizen];
        if (met.first != now.day) met = {now.day, 0};
        const bool first = ++met.second == 1;
        if (m.meets.size() > 400) m.meets.erase(m.meets.begin()->first == now.citizen ? std::next(m.meets.begin()) : m.meets.begin());
        // The fifth time in a day there is nothing left to say, and a nod says it.
        if (t.tags.count("fifth") && !(text = t.say("greet_nod")).empty()) return done(text);
        // What she has done to him comes before anything he has only seen, or been asked.
        if (first && !now.mine.empty()) { m.deed = true; return done(now.mine); }
        text = t.remembers();
        if (text.empty() && (t.tags.count("saw_good") || t.tags.count("saw_bad") || t.tags.count("told_of")) && dice(now.citizen, uint32_t(now.day)) % 100 < 70) m.deed = !(text = t.say("deed_seen")).empty();
        if (text.empty() && first && (t.tags.count("car_here") || t.tags.count("car_saw") || t.tags.count("car_told")) && dice(now.citizen, uint32_t(now.day) + 0x0ca5u) % 100 < 55 && !(text = t.say("car_hello")).empty()) {
            const std::wstring asks = t.back("car_hello", 34);
            return done(asks.empty() ? text : text + L" " + asks);
        }
        return done(text.empty() ? t.say("greet") : text);
    }
    default: break;
    }
    // Of Lara, by her name.
    {
        std::wstring q = question;
        for (auto& c : q) if (c >= L'A' && c <= L'Z') c = wchar_t(c + 32);
        for (const wchar_t* w : {L"lara", L"croft", L"\ub77c\ub77c", L"\ud06c\ub85c\ud504\ud2b8"}) if (q.find(w) != std::wstring::npos) {
            key = "lara";
            return done(now.knows == 3 ? t.say(".her_face") : now.knows == 2 ? !now.tale.empty() && !m.said.count(now.tale) ? now.tale : t.say(".her_name") : t.say(".her_unheard"));
        }
    }
    if (top && plain) {
        if (m.asked.count(top->key) == 0 || std::strcmp(top->key, "news") == 0) {
            const std::string q = top->key;
            text = t.hint(q == "news" ? 45 : q == "famous_for" || q == "where_go" || q == "she_bored" ? 60 : q == "offer_help" ? 100 : 0, q == "offer_help");
            if (!text.empty()) { key = q; return done(text); }
            text = t.say(top->key);
            if (!text.empty()) {
                key = q;
                const std::wstring asks = text.size() < (now.ko ? 58u : 120u) ? t.back(q.c_str()) : std::wstring();
                if (q == "news") m.told = true;
                return done(asks.empty() ? text : text + L" " + asks);
            }
        } else if (!(text = t.say(top->key)).empty()) return done(text);
    }
    switch (what) {
    case citizens::AskName: key = "name"; text = t.say(".name"); break;
    case citizens::AskAge: key = "age"; text = t.say(".age"); break;
    case citizens::AskLara:
        key = "lara";
        if (!now.mine.empty() && !m.said.count(now.mine)) { text = now.mine; break; }
        if (!now.met.empty()) { text = now.met; break; }
        if (t.tags.count("saw_good") || t.tags.count("saw_bad") || t.tags.count("told_of")) {
            text = m.deed ? std::wstring() : t.say("deed_seen");
            m.deed = true;
        }
        if (text.empty()) text = t.tags.count("firsttalk") ? t.say(m.asked.count("lara") ? "just_met" : t.tags.count("knowsher") ? ".her_face" : ".her_none") : t.say(t.tags.count("faded") ? ".lara_faded" : ".lara_known");
        break;
    case citizens::AskToday: key = "today"; text = t.hint(30); if (text.empty() && book.today(now.day, now.ko).empty()) text = t.say(dice(now.citizen, uint32_t(now.minute / 30)) % 100 < 45 ? "news" : "today_plain"); break;
    case citizens::AskHeard:
        key = "heard";
        text = t.hint(40);
        if (!text.empty()) break;
        if (m.asked.count("heard") || dice(now.citizen, uint32_t(now.minute / 30 + 7)) % 100 < 50) { text = t.say("news"); m.told = !text.empty(); }
        break;
    case citizens::AskTold: if (!m.asked.count("heard") && !m.told) text = t.say("what_now"); break;
    case citizens::AskLike: key = "like"; text = t.say("free_time"); break;
    case citizens::AskMore: if (deep <= 0) text = t.say("what_now"); break;
    case citizens::AskWork: case citizens::AskHome: case citizens::AskFamily: case citizens::AskPast: {     // once is enough
        key = what == citizens::AskWork ? "work" : what == citizens::AskHome ? "home" : what == citizens::AskFamily ? "family" : "past";
        if (!m.asked.count(key)) break;
        std::wstring s = book.say(now.citizen, what == citizens::AskWork ? citizens::Work : what == citizens::AskHome ? citizens::Home : what == citizens::AskFamily ? citizens::Family : citizens::Past, now.ko);
        size_t end = 0;                                     // its first sentence
        while (end < s.size() && s[end] != L'.' && s[end] != L'!' && s[end] != L'?') ++end;
        if (end < s.size() && s[end] != L'?' && end < (now.ko ? 44u : 90u)) t.given["short"] = s.substr(0, end + 1);
        text = t.say(t.given.count("short") ? ".again" : ".again_long");
        break;
    }
    case citizens::AskDoing: if (top && plain && (text = t.say("today_plain")).empty()) text = t.say("dont_know");              // of another day, and he had nothing to say to that
        if (text.empty() && !(top && plain) && dice(now.citizen, uint32_t(now.minute / 30 + 29)) % 100 < 65) text = t.say("doing");
        break;
    case citizens::AskIssue: if (m.asked.count("issue")) text = t.say("that_is_all"); key = "issue"; break;
    case citizens::NoTopic:
        if (top) text = t.say(top->key);
        if (text.empty()) text = t.say("dont_know");
        break;
    default: break;
    }
    if (text.empty()) {                                     // citizens.dat knows it: noted all the same
        ++m.turns;
        if (!key.empty()) m.asked.insert(key);
        return {};
    }
    return done(text);
}
}
} }
