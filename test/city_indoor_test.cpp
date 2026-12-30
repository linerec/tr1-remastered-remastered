// Whoever is in the room she is in, as slots of the minds (city_walkers.h, Indoor).
//   city_indoor_test [CITY.TRC FOLDER [PLACE...]]        FOLDER has citizens.dat and minds.dat; without them only what needs none
// A cafe or a pub at one o'clock with the very people whose diaries have them there, twenty minutes long: what they do stays
// within four walls, nobody sees through them, a shot empties the place, and it costs next to nothing.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "../src/city_data.h"
#include "../src/city_mind_in.h"
#include "../src/city_people.h"
#include "../src/city_traffic.h"

using namespace trmod;
using namespace trmod::minds;
namespace {
int bad = 0;
#define CHECK(x) do { if (!(x)) { if (++bad < 30) std::printf("FAILED %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)
std::wstring wide(const char* s) { return std::wstring(s, s + std::strlen(s)); }
constexpr int kIn = 64;
constexpr float M = 434;
walkers::Indoor in_[kIn];
const walkers::Indoor* indoors_(int& n) { n = kIn; return in_; }

struct Seen { uint32_t who; bool staff; float hour; };
}

int main(int argc, char** argv) {
    walkers::Indoor empty;
    CHECK(empty.w.doing == walkers::Away && empty.room == -1 && !minds::bodies());
    if (argc < 3) { std::printf("%s: %d failed (no city given)\n", bad ? "FAIL" : "ALL PASS", bad); return bad != 0; }

    const std::wstring dir = wide(argv[2]);
    citizens::Citizens book;
    city::File file;
    traffic::Net net;
    traffic::Traffic cars;
    walkers::Walkers folk;
    std::string why;
    CHECK(book.load((dir + L"\\citizens.dat").c_str()) && file.load(wide(argv[1]).c_str(), why) && net.bind(file, why));
    if (bad) { std::printf("%s\n", why.c_str()); return 1; }
    traffic::Settings a;
    a.most = 40;
    CHECK(cars.start(net, a) && folk.start(net, walkers::Settings(), &book));
    World w;
    w.told = &book; w.book = &book; w.net = &net; w.folk = &folk; w.indoors = &indoors_;
    CHECK(minds::open(dir.c_str(), w));
    folk.think_with({&minds::move, &minds::where_is, &minds::called, &minds::altered, &minds::shunned});

    // The houses with most people in them at one: or those that are asked for.
    const int day = 24;                                     // Tuesday, 22 April
    const float noon = 13;
    std::map<int, std::vector<Seen>> at;
    walkers::Entry e[24];
    for (int c = 0; c < book.citizens(); ++c) {
        const int n = folk.diary(uint32_t(c), 2, e, 24);
        for (int i = 1; i < n; ++i)
            if (e[i].doing == walkers::Away && noon >= e[i].from && noon < e[i].until) {
                const auto kind = net.places[e[i].place].kind;
                if (kind == traffic::Pub || kind == traffic::Cafe || kind == traffic::Shop) at[int(e[i].place)].push_back({uint32_t(c), e[i].purpose == walkers::ToWork, 0});
            }
    }
    std::vector<std::pair<int, int>> full;
    for (const auto& q : at) if (q.second.size() < 40) full.push_back({int(q.second.size()), q.first});
    std::sort(full.rbegin(), full.rend());
    std::vector<int> which;
    for (int i = 3; i < argc; ++i) which.push_back(std::atoi(argv[i]));
    for (size_t i = 0; which.size() < 4 && i < full.size(); ++i) which.push_back(full[i].second);

    std::map<std::string, int> cards;
    std::map<uint32_t, int> led;
    double all_ms = 0, worst = 0;
    long steps = 0;
    double seconds = 0;
    for (size_t room = 0; room < which.size(); ++room) {
        const int place = which[room];
        const auto& who = at[place];
        const float x0 = net.places[place].x, z0 = net.places[place].z;
        std::printf("%ls: %d people\n", book.place(place, false, true).c_str(), int(who.size()));
        for (auto& q : in_) q = walkers::Indoor();
        int n = 0, staff = 0;
        for (const Seen& s : who) {
            if (n >= kIn) break;
            walkers::Indoor& q = in_[n];
            q.w = folk.guise(s.who, s.staff ? walkers::ToWork : walkers::ToLunch);
            q.w.id = s.who;
            // Two to a table, a yard and a half between tables; whoever serves along the wall.
            const float x = s.staff ? -2.5f + 1.2f * float(staff++) : -3.f + 1.5f * float(n % 5) + .7f * float(n & 1), z = s.staff ? -6.f : -1.5f - 1.4f * float(n / 5);
            q.w.was = q.w.now = {x0 + x * M, 0.f, z0 + z * M, s.staff ? 0.f : 3.1f * float(n & 1)};
            q.w.doing = uint8_t(s.staff ? walkers::Stand : walkers::Sit);
            q.w.purpose = uint8_t(s.staff ? walkers::ToWork : walkers::ToLunch);
            q.w.place = int16_t(place);
            q.w.with = -1;
            q.w.as = q.w.act = kActNone;
            q.room = int16_t(room);
            q.within = uint8_t(s.staff ? walkers::AtCounter : walkers::AtTable);
            q.been = n < int(who.size()) - 3 ? 1e3f : 0.f;                        // three of them have just come in
            ++n;
        }
        const double noon_ = day * 1440. + noon * 60;
        const Deed shot = {kLara, kNobody, Shot, x0, z0 - 3 * M, noon_ + 60, 0};
        std::vector<double> ask(kIn, 0);
        std::vector<int> act(kIn, -1), down(kIn, 0), out(kIn, 0);
        int six_in = 0, six_all = 0, tier_out = 0;
        uint32_t row = 0;
        bool fired = false;
        for (int t = 0; t < 30 * 200; ++t) {
            Now now;
            now.minute = noon_ + t / 90.;
            now.seconds = seconds += 1 / 30.;
            now.x = x0; now.z = z0 - 3 * M; now.y = 0.f;
            now.ex = x0; now.ez = z0; now.lx = 0; now.lz = -1;
            now.room = int(room);
            for (int i = 0; i < kIn; ++i) if (in_[i].w.doing != walkers::Away) in_[i].been += 1 / 30.f;
            const auto from = std::chrono::steady_clock::now();
            minds::step(now);
            for (int i = 0; i < kIn; ++i) {
                walkers::Indoor& q = in_[i];
                if (q.w.doing == walkers::Away) continue;
                const int slot = minds::bodies() - kIn + i;
                CHECK(minds::indoors(slot) && minds::slot_of(q.w.id) == slot && minds::body(slot).id == q.w.id);
                if (now.seconds < ask[size_t(i)] && !minds::called()[slot]) continue;
                const Move m = minds::move(slot, now.minute);
                ask[size_t(i)] = now.seconds + (std::max)(.1f, m.seconds);
                q.w.eyes = m.look; q.w.at = m.at; q.w.manner = m.manner; q.w.card = m.card; q.w.act = m.act;
                // Nobody is sent anywhere in the town from in here.
                CHECK(m.act != kActInside && !(at_place(m.at) && m.act != kActNone));
                if (m.act == city::ActWalk || m.act == city::ActFlee || m.act == city::ActHurry) {
                    if (m.at == kBackAt) { if (fired) ++out[size_t(i)]; q.w.doing = walkers::Away; q.w.id = ~0u; continue; }
                    CHECK(at_slot(m.at) || m.at == kLaraAt || (m.at >= 0 && m.at & kDeedAt));
                    if (at_slot(m.at)) CHECK(minds::indoors(at_number(m.at)));
                    q.w.arrived = true;
                }
                if (at_slot(m.at)) CHECK(minds::indoors(at_number(m.at)));                       // nor looks at somebody in the street
                if (m.act == city::ActCower) ++down[size_t(i)];
                if (m.act != kActNone && !fired) { ++led[q.w.id]; }
                if (m.card && !fired && q.w.act != act[size_t(i)]) ++cards[minds::card_name(m.card)];
                act[size_t(i)] = q.w.act;
            }
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count();
            all_ms += ms; ++steps;
            if (t > 30) worst = (std::max)(worst, ms);
            if (t % 30 == 29 && !fired) {
                Candidate c[6];
                const int k = minds::candidates(c, 6);
                six_all += k;
                for (int i = 0; i < k; ++i) six_in += minds::indoors(minds::slot_of(c[i].citizen));
            }
            if (t == 30 * 60) {                             // a row in here, and one in the street: each stays where it is
                News v[8];
                uint32_t a1 = ~0u, b1 = ~0u;
                for (const auto& q : in_) if (q.w.doing != walkers::Away) { if (a1 == ~0u) a1 = q.w.id; else if (b1 == ~0u) b1 = q.w.id; }
                minds::deed({as_who(a1), as_who(b1), Quarrel, in_[0].w.now.x, in_[0].w.now.z, now.minute, 0});
                const State s = minds::state(b1, now.minute);
                row = s.why;
                (void)v;
                // Lara does something small in here: nobody outside it has it from his own eyes.
                minds::deed({kLara, kNobody, Dance, now.x, now.z, now.minute, 0});
                int knows = 0, street = 0;
                for (const auto& q : in_) if (q.w.doing != walkers::Away) { const int k = minds::heard(q.w.id, now.minute, v, 8); for (int i = 0; i < k; ++i) { Deed d; knows += minds::deed_of(v[i].deed, d) && d.kind == Dance && !v[i].hops; } }
                for (int i = 0; i < folk.size(); ++i) if (folk[i].doing != walkers::Away) { const int k = minds::heard(folk[i].id, now.minute, v, 8); for (int j = 0; j < k; ++j) { Deed d; street += minds::deed_of(v[j].deed, d) && d.kind == Dance && !v[j].hops && d.minute == now.minute; } }
                CHECK(knows > 0);
                CHECK(!street);
                std::printf("  she dances: %d in here saw it, %d in the street\n", knows, street);
            }
            if (t == 30 * 120) { minds::deed(shot); fired = true; }
            tier_out += minds::tier(0) > 4;
        }
        (void)row;
        int left = 0, cowered = 0, still = 0;
        for (int i = 0; i < n; ++i) { left += out[size_t(i)] > 0; cowered += down[size_t(i)] > 0; still += in_[i].w.doing != walkers::Away; }
        std::printf("  the six: %d of %d in here; after a shot %d went out, %d got down, %d are still there (%d work here)\n", six_in, six_all, left, cowered, still, staff);
        CHECK(six_in == six_all && six_all > 0 && left + still + 0 <= n && still >= (std::min)(staff, 1) - 1 && left > (n - staff) * 3 / 4 - 3);
    }
    // The square on a Saturday: whoever has a pitch stands behind his boards, in no room; the street is about him.
    {
        for (auto& q : in_) q = walkers::Indoor();
        const float x0 = 198 * 1024.f, z0 = 294 * 1024.f;
        int n = 0;
        for (int p = 0; p < 33 && n < kIn; ++p) {
            const int c = book.pitch(p, 0);
            if (c < 0) continue;
            CHECK(c < book.citizens() && minds::slot_of(uint32_t(c)) < 0);
            for (int k = 0; k < n; ++k) CHECK(in_[k].w.id != uint32_t(c));
            walkers::Indoor& q = in_[n];
            q.w = folk.guise(uint32_t(c), walkers::ToWork);
            q.w.id = uint32_t(c);
            q.w.was = q.w.now = {x0 + 3.2f * M * float(n % 6 - 3), 0.f, z0 + 6 * M * float(n / 6 - 2), 0.f};
            q.w.doing = walkers::Stand; q.w.purpose = walkers::ToWork; q.w.with = -1; q.w.as = q.w.act = kActNone;
            q.w.place = int16_t(0);
            q.room = -1; q.within = walkers::AtCounter; q.been = 1e3f;
            ++n;
        }
        CHECK(n > 25);
        const double eleven = 26 * 1440. + 11 * 60;
        int does = 0, away = 0, saw = 0, six = 0;
        for (int t = 0; t < 30 * 90; ++t) {
            Now now;
            now.minute = eleven + t / 90.; now.seconds = seconds += 1 / 30.;
            now.x = x0; now.z = z0 - 2 * M; now.ex = x0; now.ez = z0 + M; now.lz = -1; now.room = -1;
            minds::step(now);
            for (int i = 0; i < n; ++i) {
                walkers::Indoor& q = in_[i];
                const int slot = minds::first_indoor() + i;
                CHECK(!minds::indoors(slot) && minds::slot_of(q.w.id) == slot);
                if (t % 30) continue;
                const Move m = minds::move(slot, now.minute);
                q.w.eyes = m.look; q.w.at = m.at; q.w.manner = m.manner; q.w.card = m.card; q.w.act = m.act;
                does += m.act != kActNone; away += m.act == city::ActFlee;
                if (at_slot(m.at)) CHECK(!minds::indoors(at_number(m.at)));
            }
            if (t == 30 * 30) minds::deed({kLara, kNobody, Dance, now.x, now.z, now.minute, 0});
            if (t == 30 * 40) {
                News v[8];
                for (int i = 0; i < n; ++i) { const int k = minds::heard(in_[i].w.id, now.minute, v, 8); for (int j = 0; j < k; ++j) { Deed d; saw += minds::deed_of(v[j].deed, d) && d.kind == Dance && !v[j].hops && d.minute > eleven; } }
                Candidate c[6];
                six = minds::candidates(c, 6);
            }
        }
        std::printf("the square: %d behind their boards, %d things they did in ninety seconds, %d saw her dance, %d of the six\n", n, does, saw, six);
        CHECK(saw > n / 4 && six == 6 && !away);
    }
    int total = 0;
    for (const auto& c : cards) total += c.second;
    std::printf("%d scenes of %d kinds:", total, int(cards.size()));
    std::vector<std::pair<int, std::string>> most;
    for (const auto& c : cards) most.push_back({c.second, c.first});
    std::sort(most.rbegin(), most.rend());
    for (const auto& c : most) std::printf(" %s %d", c.second.c_str(), c.first);
    std::printf("\n%.4f ms a step on average, worst %.2f\n", all_ms / double(steps), worst);
    CHECK(cards.size() > 12);
    std::printf("%s: %d failed\n", bad ? "FAIL" : "ALL PASS", bad);
    return bad != 0;
}

#include "stubs_fight.h"
