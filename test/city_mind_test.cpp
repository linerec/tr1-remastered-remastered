// The minds of Kingsmere.
//   city_mind_test [CITY.TRC FOLDER]        FOLDER has citizens.dat and minds.dat; without them only what needs none
// The one law above all: two hundred people followed minute by minute through a week, some of them pushed about on the
// way, feel at every minute what somebody finds who asks for that minute alone, later, in any order. And their gauges,
// run like a clock in small steps, come to the same.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "../src/city_data.h"
#include "../src/city_mind_in.h"
#include "../src/city_traffic.h"

using namespace trmod;
using namespace trmod::minds;
namespace {
int bad = 0;
#define CHECK(x) do { if (!(x)) { if (++bad < 30) std::printf("FAILED %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)
bool same(const State& a, const State& b) { return !std::memcmp(a.need, b.need, sizeof a.need) && !std::memcmp(a.feel, b.feel, sizeof a.feel) && a.stress == b.stress && a.energy == b.energy && a.mood == b.mood && a.why == b.why; }
std::wstring wide(const char* s) { return std::wstring(s, s + std::strlen(s)); }
}

int main(int argc, char** argv) {
    CHECK(as_citizen(as_who(0)) == 0 && as_who(0) != kLara && at_place(kPlaceAt | 7) && !at_slot(kPlaceAt | 7) && at_number(kSlotAt | 9) == 9 && !at_place(kNoWhere));
    CHECK(!minds::ready() && state(5, 1000).mood == Even && !minds::open(L".", World()));
    CHECK(!mood_word(Tired, true).empty() && mood_word(Moods, false).empty() && !std::strcmp(deed_name(Shove), "shove") && !std::strcmp(deed_name(Animal), "animal"));
    if (argc < 3) { std::printf("%s: %d failed (no city given)\n", bad ? "FAIL" : "ALL PASS", bad); return bad != 0; }

    const std::wstring dir = wide(argv[2]);
    citizens::Citizens book;
    city::File file;
    traffic::Net net;
    std::string why;
    CHECK(book.load((dir + L"\\citizens.dat").c_str()) && file.load(wide(argv[1]).c_str(), why) && net.bind(file, why));
    if (bad) { std::printf("%s\n", why.c_str()); return 1; }
    World w;
    w.told = &book;
    w.book = &book;
    w.net = &net;
    CHECK(minds::open(dir.c_str(), w));
    CHECK(in::g.n == uint32_t(book.citizens()));
    const int people = book.citizens();

    // ---- every word there is
    for (int c = 0; c < people; c += 7)
        for (double m : {20 * 1440. + 500, 20 * 1440. + 1100, 250 * 1440. + 700}) {
            const State s = state(uint32_t(c), m);
            CHECK(s.mood < Moods && s.why_need < Needs);
            for (int i = 0; i < Needs; ++i) CHECK(s.need[i] <= 100);
            for (int i = 0; i < Feelings; ++i) CHECK(s.feel[i] <= 100);
            CHECK(!s.why || (!why_words(uint32_t(c), s, false).empty() && !why_words(uint32_t(c), s, true).empty()));
        }

    // ---- a day holds together: it covers from four to four, and goes over into the next
    int most = 0;
    for (int c = 0; c < people; c += 3)
        for (int day = 14; day < 22; ++day) {
            const in::Digest d = in::digest(uint32_t(c), day);
            const in::Digest e = in::digest(uint32_t(c), day + 1);
            most = (std::max)(most, d.n);
            CHECK(d.n > 0 && d.n < in::kSegs && d.seg[0].from == 4.f);
            for (int i = 1; i < d.n; ++i) CHECK(d.seg[i].from > d.seg[i - 1].from && d.seg[i].from < 28.f);
            const in::Seg& s = d.seg[d.n - 1];
            const float rest = in::clamp(s.v[in::CRest] + s.s[in::CRest] * (28 - s.from), 0.f, in::kCap[in::CRest]);
            if (s.at == in::Asleep && s.from < 27.5f) CHECK(std::fabs(rest - e.seg[0].v[in::CRest]) < 1.5f);
        }

    // ---- the one law. Without the town's own quarrels: they are more news in a week than there is room for, and what is old goes.
    in::boils = false;
    std::vector<uint32_t> who;
    for (int i = 0; i < 200; ++i) who.push_back(uint32_t((i * 6151 + 17) % people));
    const double from = 16 * 1440., until = from + 7 * 1440;
    struct Blow { double at; uint32_t who; uint8_t kind; };
    std::vector<Blow> blow;
    for (int i = 0; i < 24; ++i) blow.push_back({from + 137 * i + 11, who[size_t(i * 37 % 200)], uint8_t(1 + i * 5 % (DeedKinds - 1))});
    Now n;
    std::vector<State> seen(size_t(200 * 7 * 1440));
    size_t next = 0;
    for (int m = 0; m < 7 * 1440; ++m) {
        const double at = from + m;
        while (next < blow.size() && blow[next].at <= at) { deed({kLara, as_who(blow[next].who), blow[next].kind, 0, 0, blow[next].at, 0}); ++next; }
        n.minute = at;
        n.seconds = m;
        for (int i = 0; i < 6; ++i) minds::step(n);         // in the game it is ninety to the minute
        for (size_t i = 0; i < 200; ++i) seen[i * 7 * 1440 + size_t(m)] = state(who[i], at);
    }
    // The news on its way may still be on its way: whoever asks late asks when it has all been reckoned.
    for (int i = 0; i < 4000; ++i) { n.seconds += 1; minds::step(n); }
    long differ = 0, told_late = 0;
    for (size_t k = 0; k < 300000; ++k) {
        const size_t i = in::dice(uint32_t(k), 1) % 200, m = in::dice(uint32_t(k), 2) % (7 * 1440);
        const State s = state(who[i], from + double(m));
        if (same(s, seen[i * 7 * 1440 + m])) continue;
        News v[8];
        // Word of a deed that reached him in the very seconds in which its way was being worked out is the one exception.
        const int got = heard(who[i], from + double(m), v, 8);
        bool fresh = false;
        for (int q = 0; q < got; ++q) { Deed d; fresh = fresh || (v[q].hops && deed_of(v[q].deed, d) && double(m) + from - d.minute < 400); }
        if (fresh) ++told_late; else ++differ;
    }
    std::printf("200 people, a week in minutes, %zu blows: 300000 late questions, %ld differ, %ld only because word was still on its way\n", blow.size(), differ, told_late);
    CHECK(differ == 0 && told_late < 300);

    // Many more deeds than there is room for the gossip of: the past may be forgotten, but never because nobody looked.
    std::vector<State> end[2];
    for (int look = 0; look < 2; ++look) {
        minds::forget();
        for (int m = 0; m < 3 * 1440; ++m) {
            n.minute = from + m;
            if (m % 43 == 0) deed({m % 86 ? as_who(who[size_t(m / 43 % 200)]) : kLara, as_who(who[size_t(m * 7 / 43 % 200)]), uint8_t(1 + m / 43 % (DeedKinds - 1)), 0, 0, n.minute, 0});
            minds::step(n);
            if (look) for (size_t i = 0; i < 200; i += 3) seen[i] = state(who[i], n.minute);
        }
        for (int c = 0; c < people; ++c) end[look].push_back(state(uint32_t(c), n.minute));
    }
    for (int c = 0; c < people; ++c) CHECK(same(end[0][size_t(c)], end[1][size_t(c)]));

    // The gauges run as a game would run them, a minute at a time, with what happens when it happens.
    double worst = 0, sum = 0;
    long count = 0;
    for (size_t i = 0; i < 200; ++i)
        for (int day = 16; day < 23; ++day) {
            const in::Digest d = in::digest(who[i], day);
            double v[in::Chans];
            for (int k = 0; k < in::Chans; ++k) v[k] = d.seg[0].v[k];
            int s = 0;
            for (int q = 0; q < 24 * 240; ++q) {            // quarters of a minute
                const float h = 4 + float(q) / 240;
                while (s + 1 < d.n && d.seg[s + 1].from <= h) {
                    ++s;                                    // a meal, a lavatory: down at once; all else goes on where it was
                    if (d.seg[s].v[in::CFood] < v[in::CFood] - 2) v[in::CFood] = d.seg[s].v[in::CFood];
                    if (d.seg[s].v[in::CToilet] < v[in::CToilet] - 2 || d.seg[s].v[in::CToilet] > v[in::CToilet] + 3) v[in::CToilet] = d.seg[s].v[in::CToilet];
                }
                if (q % 240 == 120)
                    for (int k = 0; k < in::Chans; ++k) {
                        const in::Seg& z = in::seg_at(d, h);
                        const double by_formula = in::clamp(z.v[k] + z.s[k] * (h - z.from), 0.f, in::kCap[k]), off = std::fabs(by_formula - v[k]);
                        worst = (std::max)(worst, off);
                        sum += off;
                        ++count;
                    }
                for (int k = 0; k < in::Chans; ++k) v[k] = (std::min)(double(in::kCap[k]), (std::max)(0., v[k] + d.seg[s].s[k] / 240.));
            }
        }
    std::printf("gauges in quarter-minute steps against the formula: %ld compared, mean off %.3f, worst %.2f of 100\n", count, sum / double(count), worst);
    CHECK(worst < 2.5);

    in::boils = true;
    // ---- what is kept comes back
    std::vector<uint8_t> kept;
    minds::save(kept);
    std::vector<State> before;
    std::vector<int> bonds;
    for (int c = 0; c < people; c += 5) { before.push_back(state(uint32_t(c), until)); const Bond b = bond(uint32_t(c)); bonds.push_back(b.trust * 7 + b.liking * 3 + b.fear); }
    minds::forget();
    CHECK(minds::load(kept.data(), kept.size()));
    minds::step(n);
    size_t k = 0;
    for (int c = 0; c < people; c += 5, ++k) { CHECK(same(before[k], state(uint32_t(c), until))); const Bond b = bond(uint32_t(c)); CHECK(b.trust * 7 + b.liking * 3 + b.fear == bonds[k]); }
    CHECK(kept.size() < 300 * 1024);
    kept[kept.size() / 2] ^= 1;
    CHECK(!minds::load(kept.data(), kept.size()));

    // ---- Westborough's rules: what one saw, what one was told and by whom are not mixed up; ordinary things go in a day
    minds::forget();
    uint32_t him = who[3];
    std::printf("the fourth of them is %d years old\n", in::person(him).age);
    for (const uint32_t c : who) if (in::person(c).age > 25 && in::person(c).age < 60) { him = c; break; }      // a grown man or woman: a baby keeps nothing
    deed({kLara, as_who(him), Shove, 0, 0, from, 0});
    deed({kLara, as_who(him), Praise, 0, 0, from + 1, 0});
    Memory mem[8];
    int many = memories(him, from + 30, mem, 8);
    CHECK(many == 2 && mem[0].source == Saw && mem[0].depth == InDetail && mem[0].from == as_who(him));
    many = memories(him, from + 3 * 1440, mem, 8);
    Deed d;
    CHECK(many == 1 && deed_of(mem[0].deed, d) && d.kind == Shove && mem[0].depth == AsVivid);
    CHECK(memories(him, from + 30 * 1440, mem, 8) == 1 && mem[0].depth == Hazy);
    n.minute = from + 10;
    for (int i = 0; i < 400; ++i) minds::step(n);
    int told = 0;
    for (int c = 0; c < people; ++c) { News v[4]; const int got = heard(uint32_t(c), from + 5 * 1440, v, 4); for (int i = 0; i < got; ++i) if (v[i].hops) { ++told; CHECK(v[i].when > from && v[i].from != as_who(uint32_t(c)) && v[i].hops <= 6); } }
    CHECK(told > 10 && told < 300);
    n.minute = from + 5 * 1440;
    minds::step(n);
    float now_[in::kScales], from_[in::kScales];
    in::gauges(him, n.minute, now_, from_);
    CHECK(now_[in::ScTrust] < from_[in::ScTrust] && now_[in::ScTrust] > from_[in::ScTrust] - 17);           // it wears off, a point a day
    Talk t = {};
    t.trust = 12; t.liking = 9; t.feel[Joy] = 30;
    talked(him, n.minute, t);
    CHECK(bond(him).talks == 1 && bond(him).liking > -20);
    promised(him, n.minute + 1440, Help);
    n.minute += 1440 + 400;
    minds::step(n);
    CHECK(memories(him, n.minute, mem, 8) > 1 && promises(nullptr, 0) == 0);
    bool sorry = false;
    for (int i = 0, m = memories(him, n.minute, mem, 8); i < m; ++i) sorry = sorry || (deed_of(mem[i].deed, d) && d.kind == PromiseBroken);
    CHECK(sorry);                                           // she did not come

    // ---- helped, it weighs less from the next day on, and is never forgotten; the day itself stays as it was
    uint32_t burdened = 0;
    for (int c = 0; c < people && !burdened; ++c) if (in::digest(uint32_t(c), 30).pressure > 45) burdened = uint32_t(c);
    const float before_ = in::digest(burdened, 30).pressure;
    const uint8_t which = in::digest(burdened, 30).which;
    const State same_day = state(burdened, 28 * 1440. + 1000);
    deed({kLara, as_who(burdened), Help, 0, 0, 28 * 1440. + 1100, 0});
    CHECK(outcome(burdened, which) == Helped && in::digest(burdened, 30).pressure < .75f * before_);
    CHECK(same(same_day, state(burdened, 28 * 1440. + 1000)));
    minds::save(kept);
    minds::forget();
    CHECK(outcome(burdened, which) == Open_ && std::fabs(in::digest(burdened, 30).pressure - before_) < .01f);
    CHECK(minds::load(kept.data(), kept.size()) && outcome(burdened, which) == Helped && in::digest(burdened, 30).pressure < .75f * before_);

    // ---- she is somebody one has heard of: it begins with the set and one's temper, and nothing of it is written down
    minds::forget();
    n.minute = 21 * 1440. + 660;
    minds::step(n);
    int fans = 0, envy = 0, plain = 0, grown = 0;
    for (int c = 0; c < people; ++c) {
        const Bond b = bond(uint32_t(c));
        if (book.age(uint32_t(c)) < 13) { CHECK(b.fear == 0 && b.envy == 0); continue; }
        ++grown; fans += b.admiration > 32; envy += b.envy > 26; plain += b.admiration < 12 && b.envy < 12;
        CHECK(!b.fear && !b.debt && !b.talks);
    }
    CHECK(fans > grown / 20 && fans < grown / 3 && envy > grown / 60 && plain > grown / 10);
    minds::save(kept);
    CHECK(kept.size() < 200);

    // ---- people are polite: a shove is a sign or an "excuse me", it takes three before one in three loses his temper, and whoever only
    // looks on looks away. And in the whole town nearly nobody shows more than nothing in particular.
    for (int times = 1; times <= 3; ++times) {
        int asked = 0, calm = 0, lost = 0;
        for (int c = 0; c < people; c += 9) {
            const in::Seg at = in::seg_at(in::digest(uint32_t(c), 21), 11.7f);
            if (book.age(uint32_t(c)) < 13 || at.with || (at.at != in::Outside && at.at != in::OnWay && at.at != in::AtShop)) continue;
            minds::forget();
            for (int i = 0; i < times; ++i) deed({kLara, as_who(uint32_t(c)), Shove, 0, 0, 21 * 1440. + 700 + i, 0});
            const State s = state(uint32_t(c), 21 * 1440. + 700 + times);
            CHECK(s.shown[Anger] <= s.feel[Anger]);
            ++asked;
            calm += s.shown[Anger] < kPlain;
            lost += s.shown[Anger] >= kBeside;
        }
        std::printf("shoved %d times: %d asked, %.0f%% show no more than a sign, %.0f%% are beside themselves\n", times, asked, 100. * calm / asked, 100. * lost / asked);
        CHECK(times == 1 ? calm > .90 * asked && lost < .01 * asked : times == 2 ? lost < .08 * asked : lost > .18 * asked && lost < .45 * asked);
    }
    minds::forget();
    int composed = 0, looked = 0, high = 0;
    for (int c = 0; c < people; c += 2)
        for (float h : {9.f, 13.f, 17.f}) {
            const State s = state(uint32_t(c), 18 * 1440. + h * 60);
            ++looked;
            composed += s.sign < kSign;
            for (uint8_t f : s.feel) if (f > 70) { ++high; CHECK(s.why || s.feel[Joy] > 70); break; }
        }
    CHECK(composed > .82 * looked && high < .02 * looked);

    // ---- one is killed: nobody hears of it twice, his own people first; it lasts, it is saved, and it is never a child
    int child = 0;
    while (book.age(uint32_t(child)) != 9) ++child;
    CHECK(!minds::killed(uint32_t(child), kLara, n.minute, 0, 0, 1));
    uint32_t dead = 0, own = kNobody;
    const in::Tie* tie = nullptr;
    for (int c = 0; c < people && own == kNobody; ++c) {
        walkers::Line day[24];
        if (book.age(uint32_t(c)) < 30 || in::lines(uint32_t(c), 22, day, 24) < 3) continue;
        const int m = in::ties(uint32_t(c), &tie);
        for (int i = 0; i < m; ++i) if (tie[i].kind == in::TMate && tie[i].close > 50 && book.age(tie[i].who) > 25 && in::lines(tie[i].who, 22, day, 24) > 2) { own = uint32_t(c); dead = tie[i].who; break; }
    }
    const State other = state(own, n.minute + 420);
    CHECK(minds::killed(dead, kLara, n.minute, 1000, 1000, 1) && minds::gone(dead) && !minds::gone(own) && !minds::killed(dead, kLara, n.minute, 0, 0, 1));
    const State kin = state(own, n.minute + 420);
    CHECK(kin.feel[Sorrow] > 60 && kin.feel[Sorrow] > other.feel[Sorrow] + 30);
    for (int c = 0; c < people; ++c) {
        News v[40];
        int same = 0;
        const int m = heard(uint32_t(c), n.minute + 9 * 1440, v, 40);
        for (int i = 0; i < m; ++i) { Deed e; same += deed_of(v[i].deed, e) && e.kind == Killed; }
        CHECK(same <= 1 && (same || uint32_t(c) == dead || book.age(uint32_t(c)) < 9));
        if (book.age(uint32_t(c)) < 13) CHECK(state(uint32_t(c), n.minute + 400).feel[Fear] <= 60);
    }
    walkers::Line line[24];
    CHECK(in::lines(dead, 22, line, 24) == 1 && in::lines(own, 22, line, 24) == 1);         // his day is over; the other stays at home
    bool church = false;
    for (int i = 0, m = in::lines(own, 26, line, 24); i < m; ++i) church = church || net.places[line[i].place].kind == traffic::Church;
    CHECK(church);                                                                          // the fifth day
    CHECK(minds::house(book.home(dead), n.minute + 1440) == BlindsDown && minds::house(book.home(dead), n.minute + 9 * 1440) == AsEver);
    n.minute += 1440;
    minds::step(n);
    const Bond after = bond(own);
    CHECK(after.liking < -40 && wanted(n.minute) > .5f && !minds::notice(dead, false).empty() && !minds::notice(dead, true).empty());
    minds::save(kept);
    minds::forget();
    CHECK(!minds::gone(dead) && in::lines(dead, 22, line, 24) > 1);
    CHECK(minds::load(kept.data(), kept.size()) && minds::gone(dead) && bond(own).liking == after.liking && in::lines(dead, 22, line, 24) == 1);

    // ---- Lara gives a secret away: the one it was kept from has it from her; the other is found out the same evening, and knows by whom
    minds::forget();
    n.minute = 21 * 1440. + 720;
    minds::step(n);
    uint32_t hider = kNobody, dark = 0;
    for (int c = 0; c < people && hider == kNobody; ++c) {
        int m = 0;
        const uint64_t* f = book.facts(uint32_t(c), m);
        for (int i = 0; i < m && hider == kNobody; ++i) {
            const citizens::Fact q = citizens::fact(f[i]);
            if (q.rel == citizens::RHidesFrom && book.age(uint32_t(c)) > 20 && book.age(q.to) > 20 && book.holds(f[i], citizens::day_of_year(21))) { hider = uint32_t(c); dark = q.to; }
        }
    }
    CHECK(hider != kNobody && !lara_knows(hider, dark, citizens::RHidesFrom));
    lara_learns(hider, dark, citizens::RHidesFrom);
    CHECK(lara_knows(hider, dark, citizens::RHidesFrom) && lara_knows(dark, hider, citizens::RIsKeptInTheDarkBy));
    const Bond then = bond(hider);
    const State dark_before = state(dark, n.minute), hider_before = state(hider, n.minute + 60);
    CHECK(lara_tells(dark, hider, -1) && !lara_tells(dark, hider, -1));
    CHECK(state(dark, n.minute).feel[Sorrow] > dark_before.feel[Sorrow] + 10 && same(hider_before, state(hider, n.minute + 60)) && bond(hider).trust == then.trust);
    n.minute = 21 * 1440. + 22 * 60;
    minds::step(n);
    CHECK(bond(hider).trust < then.trust - 20 && heard(hider, n.minute, nullptr, 0) == 0);
    minds::save(kept);
    minds::forget();
    CHECK(minds::load(kept.data(), kept.size()) && bond(hider).trust < then.trust - 20 && lara_knows(hider, dark, citizens::RHidesFrom) && !lara_tells(dark, hider, -1));
    minds::forget();

    using Clock = std::chrono::steady_clock;
    volatile int sink = 0;
    const auto a = Clock::now();
    for (int c = 0; c < 12000; ++c) sink = sink + state(uint32_t(c), until + 700).stress;
    const auto b = Clock::now();
    for (int q = 0; q < 40; ++q) for (int c = 0; c < 1500; ++c) sink = sink + state(uint32_t(c), until + 700 + q).stress;
    const auto e = Clock::now();
    std::printf("a state asked for the first time %.2f us, again %.2f us; at most %d pieces in a day; %.1f MB; kept %zu bytes\n", std::chrono::duration<double, std::micro>(b - a).count() / 12000,
                std::chrono::duration<double, std::micro>(e - b).count() / 60000, most, double(stats().bytes) / 1048576, kept.size());
    minds::close();
    std::printf("%s: %d failed\n", bad ? "FAIL" : "ALL PASS", bad);
    return bad != 0;
}

#include "stubs_fight.h"
