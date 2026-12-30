// Offline test of city_press.cpp: what is on the air and in what order, a record of hers, a sentence for the editor and its correction,
// the reporter's questions through a year of her life, and a line in the paper for each level.
#include "../src/city_press.h"
#include "../src/almanac.h"
#include "../src/city_fame.h"
#include "../src/citytape.h"
#include "../src/exchange.h"
#include "../src/year.h"
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <set>
#include <string>
namespace trmod {
uint8_t* g_base = nullptr;
void log(const char*, ...) {}
int cfg_int(const wchar_t*, const wchar_t*, int d) { return d; }
void cfg_set_int(const wchar_t*, const wchar_t*, int) {}
bool cfg_testing() { return true; }
}
using namespace trmod;
static int good = 0, bad = 0;
static void check(bool ok, const char* what) { ok ? ++good : ++bad; if (!ok) printf("FAILED %s\n", what); }
static std::string say(const std::wstring& w) { std::string s; for (wchar_t c : w) s += c < 128 ? char(c) : '?'; return s; }
static void day_and_hour(int count, float hour) { daylight::clock_ticks() = int(((count - 87) * 1440 + hour * 60 - 480) * 90); }
int main() {
    exchange::Exchange x;
    tape::stock(x);
    day_and_hour(100, 10.f);
    check(year::count() == 100 && std::fabs(year::hour() - 10.f) < .02f, "the clock");
    fame::open(nullptr);
    fame::rehearse(0x7C1, 0);
    // ---- the air
    int talked = 0, ads = 0, music = 0, wrong = 0;
    for (int i = 0; i < 4000; ++i) {
        x.now.day = 100; x.now.second = 10 * 3600. + i * .1;
        x.s.air += .1;
        press::tick(x, .1f);
        const auto a = press::on_air(false), k = press::on_air(true);
        talked += a.what == press::Speech; ads += a.what == press::Advert; music += a.music;
        if (a.music != (a.tune >= 0) || a.into > a.length + .01f || a.who.empty() || k.who.empty() || (a.line.empty() == (a.what == press::Speech || a.what == press::Advert)) || a.host < 0) ++wrong;
        if (i == 700) {
            press::Order o[40];
            const int n = press::order(o, 40, false);
            int now = 0;
            float end = -1e9f;
            bool row = true;
            for (int q = 0; q < n; ++q) { now += o[q].now; if (q && std::fabs(o[q].at - end) > .3f) row = false; end = o[q].at + o[q].length; }
            check(n > 6 && now == 1 && row, "the running order");
            for (int q = 0; q < n; ++q) printf("   %6.1f %5.1f %s%s\n", o[q].at, o[q].length, o[q].now ? "> " : "  ", say(o[q].text).c_str());
        }
        if (i == 1500) {
            check(press::choose(3) && !press::choose(1) && press::chosen().record == -1, "a record");
        }
        if (i == 1501) check(press::chosen().record == 3 && press::chosen().seconds < 0, "it waits for the sentence");
    }
    check(!wrong, "what is on the air is told whole");
    check(talked > 200 && ads > 50 && music > 1500, "talk, adverts, records");
    float l = 0, r = 0;
    press::loudspeaker(.4f, .5f);
    check(press::speaker(l, r) && l == .4f, "a loudspeaker");
    x.s.air += 1; press::tick(x, 1);
    check(!press::speaker(l, r), "which is silent if nobody asks");
    // ---- her sentence
    std::wstring h, t;
    check(press::given() == -1 && press::print_tomorrow(4) && press::given() == 4 && !press::print_tomorrow(1), "one sentence a day");
    check(!press::box(100, false, h, t) && press::box(101, false, h, t) && say(t).find("busted") != std::string::npos, "tomorrow, with a misprint");
    check(press::box(102, true, h, t) && !t.empty() && !press::box(103, false, h, t), "and then a correction");
    // ---- the newsroom
    x.s.air += 6; press::tick(x, 1);
    int lines = 0;
    for (int i = 0; i < 6; ++i) { const auto e = press::board(i, false), k = press::board(i, true); check(e.empty() == k.empty(), "the board in both languages"); if (!e.empty()) { ++lines; printf("   board: %s\n", say(e).c_str()); } }
    for (int i = 0; i < 8; ++i) if (const auto e = press::wire(i, false); !e.empty()) printf("   wire: %s\n", say(e).c_str());
    check(lines >= 2 && !press::wire(1, true).empty(), "there is something on it");
    // ---- the reporter, all through a year: he asks in every second week, nothing twice before the rest, nothing she has not done
    std::set<std::string> asked;
    int interviews = 0, twice = 0, spoiled = 0;
    const uint32_t stage[] = {0, 1, 3, 0xF, 0x3CF, 0x7CF, 0xFCF, 0x4FCF, 0x1CFCF, 0x7CFCF};
    for (int d = 104; d < 104 + 300; d += 3) {
        day_and_hour(d, 11.f);
        fame::rehearse(stage[(d - 104) / 31 % 10], 0);
        if (d % 365 >= 242 && d % 365 <= 248) { check(!press::asks(), "that week he asks nothing"); continue; }
        check(press::asks(), "he has something to ask");
        auto a = press::begin(false);
        check(!a.line.empty() && a.rows.size() == 2, "hello");
        a = press::answer(0, false);
        int n = 0;
        while (!a.over && n < 5) {
            check(a.rows.size() == 3, "three answers");
            if (!asked.insert(say(a.line)).second && interviews < 4) ++twice;
            if (fame::spoils(a.line.c_str())) ++spoiled;
            a = press::answer(n % 3, false);
            ++n;
        }
        check(n >= 2 && n <= 3 && !press::asks(), "two or three questions, and done for today");
        ++interviews;
        std::vector<std::wstring> v;
        check(!press::interview(d % 365, false, h, v) && press::interview((d + 1) % 365, false, h, v) && !v.empty() && v.size() <= 2 && press::interview((d + 1) % 365, true, h, v), "in the paper next day");
        for (const auto& q : v) if (fame::spoils(q.c_str())) ++spoiled;
        check(!press::interview((d + 2) % 365, false, h, v), "and only then");
    }
    if (twice || spoiled) printf("   twice %d, given away %d\n", twice, spoiled);
    check(!twice && !spoiled, "nothing twice in a month, nothing given away");
    check(asked.size() >= 24, "he gets through his list");
    printf("   %d interviews, %zu questions\n", interviews, asked.size());
    // ---- not now: he comes again tomorrow, or in an hour
    day_and_hour(500, 11.f);
    press::begin(false);
    check(press::answer(1, false).over && press::asks(), "not now is no answer");
    // ---- levels
    fame::rehearse(~0u, -1);
    fame::tick((500 - 87) * 1440 + 11 * 60., 1);
    fame::rehearse_level(1, 7);
    std::wstring head, text;
    check(!fame::level_news(501 % 365, false, head, text), "no news from an unfinished expedition"); // JOY trek
    fame::rehearse(fame::bit(fame::Rig), fame::ByProgress);
    check(!fame::level_news(500 % 365, false, head, text) && fame::level_news(501 % 365, false, head, text) && say(head).find("FORTY") != std::string::npos, "a level is in the paper of the next morning");
    fame::rehearse_level(0, 2); fame::rehearse_level(0, 4);
    check(fame::level_of(0, 4) == fame::Peru && fame::level_of(2, 6) == fame::Pacific && fame::level_of(0, 21) == -1, "which chapter a level is of");
    printf("%d good, %d bad\nRESULT: %s\n", good, bad, bad ? "FAIL" : "ALL PASS");
    return bad != 0;
}
