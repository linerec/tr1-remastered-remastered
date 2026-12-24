// A week of Kingsmere before anybody plays it: what is dull, what is seen twice, what cannot be.
//   rehearse CITY.TRC MINDS inside [FIRST_DAY]              everybody's week, a look every quarter of an hour
//   rehearse CITY.TRC MINDS street DAY [FROM TO]            one day of the streets, thirty times a second of ours, all over the town
//   rehearse CITY.TRC MINDS calm DAY [FROM TO]              the same, and nothing is made to happen: how people carry themselves
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "../src/city_data.h"
#include "../src/city_mind_in.h"
#include "../src/city_people.h"
#include "../src/city_traffic.h"
#include "../src/year_air.h"

using namespace trmod;
using namespace trmod::minds;
namespace {
std::string u8(const std::wstring& s) {
    std::string o;
    for (wchar_t c : s) {
        if (c < 128) o += char(c);
        else if (c < 0x800) { o += char(0xC0 | c >> 6); o += char(0x80 | (c & 63)); }
        else { o += char(0xE0 | c >> 12); o += char(0x80 | (c >> 6 & 63)); o += char(0x80 | (c & 63)); }
    }
    return o;
}
citizens::Citizens book;
city::File file;
traffic::Net net;
template <class M> std::vector<std::pair<int, std::string>> most(const M& m) { std::vector<std::pair<int, std::string>> v; for (const auto& q : m) v.push_back({q.second, q.first}); std::sort(v.rbegin(), v.rend()); return v; }

int inside(int first) {
    const int people = book.citizens();
    static const char* const day_[] = {"Sat", "Sun", "Mon", "Tue", "Wed", "Thu", "Fri"};
    std::vector<uint16_t> moods(size_t(people), 0);         // which moods he has had
    std::vector<int> changes(size_t(people), 0), hungry(size_t(people), 0), full(size_t(people), 0);
    std::vector<uint8_t> last(size_t(people), 0xFF);
    std::vector<float> joy(size_t(people), 0.f);
    std::map<std::string, int> why;
    int pinned[Needs] = {}, n = 0, crowd_most = 0;
    std::string crowd_why;
    for (int d = 0; d < 7; ++d) {
        int all[Moods] = {};
        double need[Needs] = {}, feel[Feelings] = {}, stress = 0;
        int awake = 0;
        for (int q = 0; q < 96; ++q) {
            const double minute = (first + d) * 1440. + 240 + q * 15;
            std::map<uint32_t, int> same;
            int up = 0;
            for (int c = 0; c < people; ++c) {
                const State s = state(uint32_t(c), minute);
                float h = 0;
                const int day = in::day_of(minute, h);
                const bool asleep = in::seg_at(in::digest(uint32_t(c), day), h).at == in::Asleep;
                for (int i = 0; i < Needs; ++i) pinned[i] += !asleep && s.need[i] >= 98;
                if (asleep) { last[size_t(c)] = 0xFF; full[size_t(c)] = 0; continue; }
                ++up; ++awake; ++n;
                ++all[s.mood];
                for (int i = 0; i < Needs; ++i) need[i] += s.need[i];
                for (int i = 0; i < Feelings; ++i) feel[i] += s.feel[i];
                stress += s.stress;
                joy[size_t(c)] += s.feel[Joy];
                moods[size_t(c)] |= uint16_t(1u << s.mood);
                if (last[size_t(c)] != 0xFF && last[size_t(c)] != s.mood) ++changes[size_t(c)];
                last[size_t(c)] = s.mood;
                full[size_t(c)] = s.need[Food] > 85 ? full[size_t(c)] + 1 : 0;
                hungry[size_t(c)] = (std::max)(hungry[size_t(c)], full[size_t(c)]);
                if (s.why && s.mood != Even) ++same[s.why];
                if (q % 8 == 2) ++why[u8(mood_word(s.mood, false)) + ": " + u8(why_words(uint32_t(c), s, false))];
            }
            for (const auto& w : same) if (up > 2000 && w.second * 1000 / up > crowd_most) { crowd_most = w.second * 1000 / up; State s = {}; s.why = w.first; crowd_why = u8(why_words(0, s, false)) + " on " + day_[(first + d) % 7] + " at " + std::to_string((4 + q / 4) % 24); }
        }
        std::printf("%s", day_[(first + d) % 7]);
        for (int i = 0; i < Moods; ++i) std::printf(" %s %.1f", u8(mood_word(uint8_t(i), false)).c_str(), 100. * all[i] / awake);
        std::printf(" | needs"); for (double v : need) std::printf(" %.0f", v / awake);
        std::printf(" | feels"); for (double v : feel) std::printf(" %.0f", v / awake);
        std::printf(" | stress %.0f\n", stress / awake);
    }
    int one = 0, still = 0, starved = 0;
    std::map<int, int> kinds;
    for (int c = 0; c < people; ++c) { const int k = [&] { int b = 0; for (uint16_t m = moods[size_t(c)]; m; m &= uint16_t(m - 1)) ++b; return b; }(); ++kinds[k]; one += k <= 1; still += changes[size_t(c)] < 7; starved += hungry[size_t(c)] > 16; }
    std::printf("moods in a week:"); for (const auto& q : kinds) std::printf(" %d: %d", q.first, q.second);
    std::printf("; always the same %d, less than one change a day %d; very hungry for over four hours %d\n", one, still, starved);
    std::printf("gauges at the end of their scale, awake, of %d looks:", n); for (int i = 0; i < Needs; ++i) std::printf(" %s %d", u8(need_word(uint8_t(i), false)).c_str(), pinned[i]);
    std::printf("\nmost of one mind at once: %.1f%% (%s); %zu different states of mind; the commonest:\n", crowd_most / 10., crowd_why.c_str(), why.size());
    const auto v = most(why);
    for (size_t i = 0; i < v.size() && i < 24; ++i) std::printf("   %.1f%% %s\n", 100. * v[i].first / (n / 8.), v[i].second.c_str());
    return 0;
}

// calm: nothing is made to happen, and what counts is how people carry themselves
int street(const std::wstring& dir, int day, double from, double to, bool calm) {
    traffic::Traffic cars;
    traffic::Settings cs;
    cs.standing = 0;
    cars.start(net, cs);
    walkers::Walkers folk;
    folk.start(net, walkers::Settings(), &book);
    World w;
    w.book = &book; w.net = &net; w.folk = &folk;
    if (!minds::open(dir.c_str(), w)) return 1;
    folk.think_with({&minds::move, &minds::where_is, &minds::called, &minds::altered, &minds::shunned});
    const int doy = citizens::day_of_year(day);
    const auto sun = year::sun_hours(doy);
    const auto ease = [](float x) { return in::smooth(x); };
    traffic::Dice dice;
    dice.s = uint32_t(day * 77 + 5);
    walkers::Scene p;
    p.x = 198 * 1024.f; p.z = 294 * 1024.f; p.day = (day + 6) % 7; p.plan = citizens::day_plan(day);
    Now n;
    std::map<std::string, int> cards, cut, deeds;
    struct Mine { uint32_t who = ~0u; uint16_t card = 0; double since = 0; float x = 0, z = 0; bool road = false; };
    std::vector<Mine> had(size_t(folk.size()));
    struct Start { uint16_t card; float x, z; double when; uint32_t who; };
    std::vector<Start> lately;
    long steps = 0, people = 0, busy = 0, twice = 0, starts = 0, road = 0, trips = 0, arrived = 0;
    std::map<std::string, int> doubled;
    double ms = 0, worst = 0;
    int over = 0;
    long level[4] = {}, voices = 0, tears = 0, blows = 0, shouts = 0, cries = 0, runs = 0;
    uint32_t told = 0;
    std::map<std::string, long> signs, plain;
    double minute = day * 1440. + from * 60;
    for (; minute < day * 1440. + to * 60; minute += 1 / 90.) {
        if (steps % 3600 == 0 && steps) {                   // on to somewhere else, where somebody is
            for (int k = 0; k < 40; ++k) { const int i = int(dice.next() % uint32_t(folk.size())); if (folk[i].doing != walkers::Away) { p.x = folk[i].now.x; p.z = folk[i].now.z; break; } }
        }
        const float h = float(std::fmod(minute, 1440.) / 60);
        const auto air = year::air(citizens::day_of_year(int(minute / 1440)), h);
        p.hour = h; p.rain = air.rain; p.minute = minute;
        n.minute = minute; n.seconds += 1 / 30.; n.x = p.x; n.z = p.z; n.ex = p.x; n.ez = p.z; n.rain = air.rain; n.snow = air.snow; n.fog = air.fog; n.wind = air.wind;
        n.dark = 1 - ease((h - sun.rise + .5f) / .8f) * ease((sun.set + .6f - h) / .8f);
        if (!calm && steps % 5400 == 2700) {                         // something happens, every three minutes something else
            static const uint8_t kinds[] = {Shove, Dance, Shot, Help, Quarrel, Crash, Tears, Stunt, Splashed, Rescue, Theft, Collapse, Broke, Fire, NearMiss, Fight, Animal, GoodNews};
            const uint8_t kind = kinds[(steps / 5400 + day * 5) % int(sizeof kinds)];
            int best = -1;
            float least = 1e30f;
            for (int i = 0; i < folk.size(); ++i) if (folk[i].doing != walkers::Away) { const float d = std::hypot(folk[i].now.x - p.x, folk[i].now.z - p.z); if (d < least) { least = d; best = i; } }
            if (best >= 0) { deed({kLara, as_who(folk[best].id), kind, folk[best].now.x + 200, folk[best].now.z, minute, 0}); ++deeds[deed_name(kind)]; }
        }
        const auto a = std::chrono::steady_clock::now();
        minds::step(n);
        const double mine = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count();
        cars.step([&] { traffic::Scene t; t.x = p.x; t.z = p.z; t.hour = h; t.rain = air.rain; return t; }());
        folk.step(p, cars);
        ++steps;
        ms += mine;
        { Deed d; while (deed_of(told + 1, d)) { ++told; if (d.who == kLara) continue; voices += d.kind == Quarrel; tears += d.kind == Tears; blows += d.kind == Fight; } }
        if (steps % 60 == 0)                                // every two seconds: what one would see of everybody who is about
            for (int i = 0; i < folk.size(); ++i) {
                const auto& q = folk[i];
                const State* s = seen(i);
                if (q.doing == walkers::Away || q.hid || !s) continue;
                int v = s->sign;
                const char* what = "";
                const auto shows = [&](int much, const char* name) { if (much > v) { v = much; what = name; } };
                if (s->sign >= kSign) { static std::map<int, std::string> kept; what = kept.emplace(s->seems, [&] { return u8(mood_word(s->seems, false)); }()).first->second.c_str(); }
                if (q.act == city::ActTalkAngry) shows(52, "raises his voice");
                if (q.act == city::ActGrief) shows(40, "tears");
                if (q.act == city::ActCower || q.act == city::ActFrozen || q.act == city::ActAghast) shows(30, "fright");
                if (q.act == city::ActLaughLoud || q.act == city::ActDance || q.act == city::ActCheer) shows(q.extra & walkers::Child ? 9 : 14, "merry");
                if (q.act == city::ActLaughLow) shows(9, "amused");
                if (q.act == city::ActYawn) shows(9, "tired");
                if (q.act == city::ActWatch || q.doing == walkers::Hurry) shows(9, "in a hurry");
                if (q.act == city::ActCough || q.act == city::ActStretch || q.manner == city::MannerLimping) shows(9, "unwell");
                if (q.doing == walkers::Run && q.mood == walkers::Scared) shows(80, "runs");
                const int l = v < kSign ? 0 : v < kPlain ? 1 : v < kBeside ? 2 : 3;
                ++level[l];
                if (l == 1) ++signs[what];
                if (l > 1) ++plain[what];
            }
        worst = (std::max)(worst, mine);
        over += mine > .6;
        people += folk.stats().out;
        arrived = folk.stats().arrived;
        lately.erase(std::remove_if(lately.begin(), lately.end(), [&](const Start& s) { return n.seconds - s.when > 20; }), lately.end());
        for (int i = 0; i < folk.size(); ++i) {
            const auto& q = folk[i];
            Mine& m = had[size_t(i)];
            if (q.doing == walkers::Away && !q.hid) { if (m.card) ++cut[card_name(m.card)]; m = Mine(); continue; }
            if (m.who != q.id) { m = Mine(); m.who = q.id; }
            busy += q.card != 0;
            if (q.card && q.act != kActNone && q.speed < 40 && q.doing != walkers::WaitKerb) {
                const int l = net.lies(q.now.x, q.now.z);
                if (!m.road && l >= 0 && l & 8 && net.lies(q.now.x + 170, q.now.z) & 8 && net.lies(q.now.x - 170, q.now.z) & 8 && net.lies(q.now.x, q.now.z + 170) & 8 && net.lies(q.now.x, q.now.z - 170) & 8) { m.road = true; ++road; }
            }
            if (q.card == m.card) continue;
            m.card = q.card;
            m.road = false;
            if (!q.card) continue;
            ++cards[card_name(q.card)];
            shouts += q.act == city::ActTalkAngry; cries += q.act == city::ActGrief;
            ++starts;
            trips += minds::at_place(q.at) && q.act == kActNone;
            for (const Start& s : lately) if (s.card == q.card && s.who != q.id && std::hypot(s.x - q.now.x, s.z - q.now.z) < 12 * 434 && n.seconds - s.when > .7) { ++twice; ++doubled[card_name(q.card)]; break; }
            lately.push_back({q.card, q.now.x, q.now.z, n.seconds, q.id});
        }
    }
    std::printf("day %d, %.0f to %.0f h: %.0f people out on average, %ld arrivals; minds %.3f ms a step, worst %.2f, %d of %ld over .6\n", day, from, to, double(people) / steps, arrived, ms / steps, worst, over, steps);
    std::printf("%ld parts in scenes, one a person every %.0f s; %.1f%% of the time in one; the same within 12 m and 20 s: %ld (%.1f%%); on the road: %ld; to somewhere: %ld\n", starts, double(people) / 30 / (std::max)(starts, 1l), 100. * busy / people, twice,
                100. * twice / (std::max)(starts, 1l), road, trips);
    {
        const double all = double(level[0] + level[1] + level[2] + level[3]) / 100;
        std::printf("MANNERS composed %.1f sign %.1f plain %.2f beside %.3f voices %ld tears %ld blows %ld shouts %ld cries %ld runs %ld |", level[0] / all, level[1] / all, level[2] / all, level[3] / all, voices, tears, blows, shouts, cries, runs);
        for (const auto& q : signs) std::printf(" %s %.1f", q.first.c_str(), q.second / all);
        std::printf(" | plain:"); for (const auto& q : plain) std::printf(" %s %.2f", q.first.c_str(), q.second / all);
        std::printf("\n");
    }
    std::printf("CARDS"); for (const auto& q : cards) std::printf(" %s=%d", q.first.c_str(), q.second);
    std::printf("\nTWICE"); for (const auto& q : most(doubled)) std::printf(" %s=%d", q.second.c_str(), q.first);
    std::printf("\nDEEDS"); for (const auto& q : deeds) std::printf(" %s=%d", q.first.c_str(), q.second);
    std::printf("\n");
    return 0;
}
}

int main(int argc, char** argv) {
    if (argc < 4) return 2;
    const std::wstring dir(argv[2], argv[2] + std::strlen(argv[2])), trc(argv[1], argv[1] + std::strlen(argv[1]));
    std::string why;
    if (!book.load((dir + L"\\citizens.dat").c_str()) || !file.load(trc.c_str(), why) || !net.bind(file, why)) { std::printf("no town: %s\n", why.c_str()); return 1; }
    if (!std::strcmp(argv[3], "street") || !std::strcmp(argv[3], "calm")) {
        return street(dir, argc > 4 ? std::atoi(argv[4]) : 16, argc > 5 ? std::atof(argv[5]) : 6, argc > 6 ? std::atof(argv[6]) : 24, argv[3][0] == 'c');
    }
    World w;
    w.book = &book; w.net = &net;
    if (!minds::open(dir.c_str(), w)) return 1;
    return inside(argc > 4 ? std::atoi(argv[4]) : 16);
}
