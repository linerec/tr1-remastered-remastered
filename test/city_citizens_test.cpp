// The people of Kingsmere as the game reads them, and the walkers living by it.
//   city_citizens_test [CITY.TRC CITIZENS.DAT]      without the files only what needs none
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "../src/city_citizens.h"
#include "../src/city_data.h"
#include "../src/city_net.h"
#include "../src/city_traffic.h"
#include "../src/city_walkers.h"

using namespace trmod;
namespace {
int bad = 0;
#define CHECK(x) do { if (!(x)) { ++bad; std::printf("FAILED %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)

// How many are out of doors at an hour, by the diaries alone.
int abroad(const walkers::Walkers& w, const traffic::Net& net, int day, float hour, const std::vector<float>& pace) {
    int n = 0;
    walkers::Entry e[24];
    for (int c = 0; c < w.citizens(); ++c) {
        const int m = w.diary(uint32_t(c), day, e, 24);
        int k = 0;
        while (k + 1 < m && e[k + 1].from <= hour) ++k;
        if (!k) continue;
        const auto &a = net.places[e[k - 1].place], &b = net.places[e[k].place];
        const float walk = std::hypot(a.x - b.x, a.z - b.z) * 1.35f / pace[size_t(c)] / 3600 * 20;
        if (hour < e[k].from + walk || e[k].doing != walkers::Away) ++n;
    }
    return n;
}
}

int main(int argc, char** argv) {
    CHECK(citizens::day_plan(0) == 5 && citizens::day_plan(1) == 6 && citizens::day_plan(2) == 6);     // Easter Monday
    CHECK(citizens::day_plan(3) == 7 && citizens::day_plan(16) == 0 && citizens::day_of_year(0) == 87);
    CHECK(citizens::topic(L"Where is the library?") == citizens::AskWay && citizens::topic(L"Hello") == citizens::AskHello);
    CHECK(citizens::topic(L"\uc131\ud568\uc774 \uc5b4\ub5bb\uac8c \ub418\uc138\uc694?") == citizens::AskName);
    if (argc < 3) { std::printf("%s: %d failed (no city given)\n", bad ? "FAIL" : "ALL PASS", bad); return bad != 0; }
    citizens::Citizens people;
    std::wstring dat(argv[2], argv[2] + std::strlen(argv[2]));
    CHECK(people.load(dat.c_str()));
    city::File file;
    std::string why;
    std::wstring trc(argv[1], argv[1] + std::strlen(argv[1]));
    CHECK(file.load(trc.c_str(), why));
    traffic::Net net;
    CHECK(net.bind(file, why));
    if (bad) { std::printf("%s\n", why.c_str()); return 1; }
    CHECK(people.places() == int(net.places.n));
    std::printf("%d citizens, %d places\n", people.citizens(), people.places());

    // ---- the timetables hold together
    walkers::Line l[32], q[32];
    long lines = 0, led = 0;
    int torn = 0;
    for (int c = 0; c < people.citizens(); ++c)
        for (int d = 0; d < 8; ++d) {
            const int n = people.day(uint32_t(c), d, l, 32);
            CHECK(n > 0 && l[0].place == people.home(uint32_t(c)));
            lines += n;
            for (int i = 0; i < n; ++i) {
                CHECK(i == 0 || l[i].from >= l[i - 1].from - .04f);
                if (l[i].lead >= 0) {
                    ++led;
                    const int m = people.day(uint32_t(l[i].lead), d, q, 32);
                    bool found = false;
                    for (int k = 0; k < m; ++k)
                        for (int j = 0; j < q[k].many; ++j) found = found || (q[k].with[j] == c && std::fabs(q[k].from - l[i].from) < .05f && q[k].place == l[i].place);
                    torn += !found;
                }
            }
            if (bad > 9) return 1;
        }
    CHECK(torn == 0);
    std::printf("%ld lines, %ld of them with somebody\n", lines, led);

    // ---- what the minds reckon from
    {
        int awake[24] = {}, kinds[citizens::RCount] = {}, facts = 0, meals = 0, levers = 0, weighed = 0;
        citizens::Matter m[6];
        int sorts[citizens::SCount] = {};
        citizens::Lever lv[8];
        citizens::With w[12];
        long company = 0;
        for (int c = 0; c < people.citizens(); ++c) {
            for (int d = 0; d < 8; ++d) {
                const citizens::DayLife o = people.life(uint32_t(c), d);
                CHECK(o.wake >= 240 && o.sleep <= 1680 && o.wake != o.sleep);
                for (int e : {o.breakfast, o.dinner, o.tea}) { CHECK(e < 0 || !o.asleep(e)); meals += e >= 0; }
                if (d == 1) for (int h = 4; h < 28; ++h) awake[h % 24] += !o.asleep(h * 60);
            }
            int n = 0;
            const uint64_t* f = people.facts(uint32_t(c), n);
            for (int i = 0; i < n; ++i) {
                const citizens::Fact o = citizens::fact(f[i]);
                CHECK(o.to < uint32_t(people.citizens()) && o.to != uint32_t(c) && o.rel < citizens::RCount && (!i || f[i - 1] < f[i]));
                ++kinds[o.rel];
                if (citizens::relation(o.rel).family == citizens::FKin) CHECK(people.kin_word(o)[0]);
                if (citizens::relation(o.rel).knows != citizens::KnownOne) CHECK(people.has(o.to, uint32_t(c), citizens::relation(o.rel).inverse, 87) == people.holds(f[i], 87));
            }
            facts += n;
            const int k = people.matters(uint32_t(c), m, 6);
            for (int i = 0; i < k; ++i) { CHECK(m[i].weight > 0 && people.kind_name(m[i].kind)[0]); weighed += m[i].weight; if (!m[i].role) levers += people.levers(m[i].kind, lv, 8) > 0; }
            if (c % 40 == 0) company += people.company(uint32_t(c), 1, 13.f, w, 12) + people.company(uint32_t(c), 5, 20.f, w, 12);
            const citizens::Body b = people.body(uint32_t(c));
            CHECK(b.pay <= citizens::Pocket && b.purse < 5);
            const citizens::Citizens::Reach far_ = people.reach(uint32_t(c));
            CHECK(far_.sort < citizens::SCount && far_.interest <= 100 && far_.road[0] <= 100);
            ++sorts[far_.sort];
            if (bad > 9) return 1;
        }
        std::printf("up on a Tuesday:");
        for (int h = 4; h < 28; h += 2) std::printf(" %dh %d", h % 24, awake[h % 24]);
        std::printf("; %.1f meals a day; %d facts:", meals / 8. / people.citizens(), facts);
        for (int i = 0; i < citizens::RCount; i += 9) std::printf(" %s %d", citizens::relation(uint8_t(i)).name, kinds[i]);
        std::printf("; %d matters Lara could do something about; with somebody %ld\n", levers, company);
        std::printf("how they take news of Lara:");
        for (int v : sorts) std::printf(" %d", v);
        std::printf("\n");
        const auto a = std::chrono::steady_clock::now();
        long sum = 0;
        for (int i = 0; i < 20000; ++i) sum += people.company(uint32_t(i * 37 % people.citizens()), i % 8, float(6 + i % 18), w, 12);
        std::printf("company: %.2f us each (%ld)\n", std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - a).count() / 20000, sum);
    }

    // ---- what is hidden comes out
    {
        int told = 0, changed = 0, more = 0, cooler = 0;
        std::vector<citizens::Citizens::Change> what;
        double worst = 0;
        for (int c = 0; c < people.citizens() && told < 300; c += 7) {
            int n = 0;
            const uint64_t* f = people.facts(uint32_t(c), n);
            for (int i = 0; i < n; ++i) {
                const citizens::Fact o = citizens::fact(f[i]);
                if (o.rel != citizens::RHidesFrom || !people.has(uint32_t(c), o.to, citizens::RHidesFrom, 87)) continue;
                const int before = people.stance(o.to, uint32_t(c), 87).g[citizens::GWarmth];
                what.clear();
                const auto from = std::chrono::steady_clock::now();
                CHECK(people.tell(o.to, uint32_t(c), o.why == citizens::CauseMatter ? int(o.cause) : -1, 87, &what));
                worst = (std::max)(worst, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count());
                CHECK(!people.tell(o.to, uint32_t(c), o.why == citizens::CauseMatter ? int(o.cause) : -1, 87));                // he has been told
                CHECK(people.has(o.to, uint32_t(c), citizens::RKnowsTroubleOf, 87) && what.size() > 1);
                cooler += people.stance(o.to, uint32_t(c), 87).g[citizens::GWarmth] < before;
                ++told;
                changed += int(what.size());
                for (const auto& w : what) more += !w.gone && citizens::fact(w.fact).why == citizens::CauseRule;
                break;
            }
        }
        uint64_t later[40];
        const std::vector<uint8_t> kept = people.save();
        long sum[2] = {};
        for (int c = 0; c < people.citizens(); ++c) for (int i = 0, n = people.later(uint32_t(c), later, 40); i < n; ++i) sum[0] += long(later[i] % 9973);
        people.forget();
        CHECK(people.load_told(kept.data(), kept.size()));
        for (int c = 0; c < people.citizens(); ++c) for (int i = 0, n = people.later(uint32_t(c), later, 40); i < n; ++i) sum[1] += long(later[i] % 9973);
        CHECK(told > 100 && sum[0] == sum[1] && kept.size() == size_t(8 + told * 8));
        std::printf("told %d secrets: %d facts changed, %d of them by rules, %d like the other less; at worst %.3f ms; %zu bytes to save\n", told, changed, more, cooler, worst, kept.size());
        people.forget();
    }

    // ---- the same feelings as Python has (stances.txt beside citizens.dat: a b day and eight numbers a line; run.py citizens stances)
    if (FILE* f = nullptr; argc > 3 && !fopen_s(&f, argv[3], "r") && f) {
        int v[11], many = 0, off = 0;
        while (fscanf_s(f, "%d %d %d %d %d %d %d %d %d %d %d", v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6, v + 7, v + 8, v + 9, v + 10) == 11) {
            const citizens::Stance s = v[1] < 0 ? people.regard(uint32_t(v[0]), uint8_t(-1 - v[1]), v[2]) : people.stance(uint32_t(v[0]), uint32_t(v[1]), v[2]);
            bool same = true;
            for (int k = 0; k < citizens::GCount; ++k) same = same && s.g[k] == v[3 + k];
            if (!same && ++off < 6) std::printf("%d %d day %d: %d %d %d %d %d %d %d %d\n", v[0], v[1], v[2], s.g[0], s.g[1], s.g[2], s.g[3], s.g[4], s.g[5], s.g[6], s.g[7]);
            ++many;
        }
        std::fclose(f);
        std::printf("%d stances compared, %d differ\n", many, off);
        CHECK(many > 1000 && !off);
        const auto from = std::chrono::steady_clock::now();
        long sum = 0;
        for (int i = 0; i < 100000; ++i) sum += people.stance(uint32_t(i * 7919 % people.citizens()), uint32_t(i * 104729 % people.citizens()), 87).g[0];
        std::printf("stance: %.0f ns each (%ld)\n", std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - from).count() / 100000, sum);
    }

    // ---- words
    std::vector<citizens::Place> at;
    for (uint32_t i = 0; i < net.places.n; ++i) at.push_back({net.places[i].x, net.places[i].z, net.places[i].kind});
    CHECK(citizens::place_mark(at.data(), int(at.size())) == people.mark());
    citizens::Now now;
    now.minute = 14 * 60;
    const wchar_t* ask[2][8] = {{L"What is your name?", L"What do you do?", L"Any family?", L"What is worrying you?", L"Why?", L"Where is the library?", L"What are you doing?", L"xyzzy"},
                               {L"\uc774\ub984\uc774 \ubb50\uc608\uc694?", L"\ubb34\uc2a8 \uc77c \ud558\uc138\uc694?", L"\uac00\uc871\uc740\uc694?", L"\ubb34\uc2a8 \uac71\uc815 \uc788\uc5b4\uc694?", L"\uc65c\uc694?", L"\ub3c4\uc11c\uad00\uc774 \uc5b4\ub514\uc608\uc694?", L"\ubb50 \ud558\uc138\uc694?", L"xyzzy"}};
    for (int c = 0; c < people.citizens(); c += 61)
        for (int ko = 0; ko < 2; ++ko) {
            int deep = 0;
            CHECK(!people.name(uint32_t(c), ko != 0).empty());
            for (const wchar_t* a : ask[ko]) {
                people.day(uint32_t(c), 5, l, 32);
                const std::wstring s = people.answer(uint32_t(c), a, now, ko != 0, deep, at.data(), l[0].place, l, true);
                CHECK(!s.empty() && s.find(L'{') == std::wstring::npos && s.find(L'[') == std::wstring::npos);
                if (c < 61) {
                    char u[1200] = {};
                    for (size_t i = 0, k = 0; i < s.size() && k < 1100; ++i) k += size_t(std::snprintf(u + k, 1190 - k, s[i] < 128 ? "%c" : "\\u%04x", unsigned(s[i])));
                    std::printf("   %s\n", u);
                }
            }
        }
    CHECK(people.today(33, false).find(L"polling") != std::wstring::npos);

    // ---- out of doors, by both diaries
    traffic::Traffic cars;
    traffic::Settings cs;
    cs.standing = 0;
    CHECK(cars.start(net, cs));
    for (int mode = 0; mode < 2; ++mode) {
        walkers::Walkers w;
        walkers::Settings s;
        CHECK(w.start(net, s, mode ? &people : nullptr));
        std::vector<float> pace;
        for (int c = 0; c < w.citizens(); ++c) pace.push_back(mode ? people.pace(uint32_t(c)) * 434.f : 1.35f * 434.f);
        walkers::Scene p;
        p.x = 200 * 1024.f; p.z = 300 * 1024.f;
        std::printf(mode ? "with the book   " : "by themselves   ");
        for (int h = 6; h < 24; ++h) {
            p.hour = float(h); p.day = 1; p.plan = 0;
            if (mode && h == 6) w.step(p, cars);            // so it knows which day
            std::printf(" %dh %d", h, abroad(w, net, 1, float(h), pace));
        }
        std::printf("\n");
        w.clear();
        // Ten minutes in the old town from half past eight, the town's clock running.
        float worst = 0, all = 0;
        int most = 0, pairs = 0, alone = 0;
        const int steps = 30 * 60 * 10;
        for (int i = 0; i < steps; ++i) {
            p.hour = 8.5f + i / 30.f / 180.f;
            cars.step([&] { traffic::Scene t; t.x = p.x; t.z = p.z; t.hour = p.hour; return t; }());
            const auto a = std::chrono::steady_clock::now();
            w.step(p, cars);
            const float ms = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - a).count();
            if (i > 30) { worst = (std::max)(worst, ms); all += ms; }
            most = (std::max)(most, w.stats().out);
            if (i % 600 == 599)
                for (int k = 0; k < w.size(); ++k) if (w[k].doing != walkers::Away) { if (w[k].with >= 0) ++pairs; else ++alone; }
        }
        const auto& t = w.stats();
        std::printf("   out %d (most %d), arrived %d, sitting %d, queueing %d, stuck %d, lost %d, astray %d; with somebody %d of %d; %.2f ms a step, worst %.1f\n",
                    t.out, most, t.arrived, t.sitting, t.queueing, t.stuck, t.lost, t.astray, pairs, pairs + alone, all / steps, worst);
        CHECK(t.out > 60);
        if (mode) {                                         // spoken to, he stops; let go, he walks on
            int slot = -1;
            for (int k = 0; k < w.size() && slot < 0; ++k) if (w[k].doing == walkers::Walk && w[k].with < 0 && std::hypot(w[k].now.x - p.x, w[k].now.z - p.z) < 60 * 1024.f &&
                w.hold(w[k].id, p.x, p.z, 1.f)) slot = k;           // whoever is crossing the road does not stop in it
            CHECK(slot >= 0);
            const uint32_t who = slot >= 0 ? w[slot].id : 0;
            int held = 0;
            for (int i = 0; i < 90; ++i) { w.hold(who, p.x, p.z, 1.f); w.step(p, cars); held += w.slot_of(who) >= 0 && w[w.slot_of(who)].doing == walkers::Talk; }
            CHECK(held > 60);
            for (int i = 0; i < 90; ++i) w.step(p, cars);
            CHECK(w.slot_of(who) < 0 || w[w.slot_of(who)].doing != walkers::Talk);
        }
    }
    std::printf("%s: %d failed\n", bad ? "FAIL" : "ALL PASS", bad);
    return bad != 0;
}

#include "stubs_fight.h"
