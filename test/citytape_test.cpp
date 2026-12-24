// Offline test for citytape.cpp: the schedule says the same thing twice, a tape says it a third time, the machine is
// honest about joins, leader, tabs and turned cassettes, and Undertow can play what she made.
#include "../src/citytape.h"
#include "../src/almanac.h"
#include "../src/city_roads.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
using namespace trmod;
using namespace trmod::exchange;
using namespace trmod::tape;
static int bad = 0;
static void expect(bool ok, const char* what, double got = 0) {
    if (!ok || got) printf("%s %-78s %.3f\n", ok ? "ok  " : "BAD ", what, got);
    else printf("ok   %s\n", what);
    bad += !ok;
}
static void run(Exchange& x, Deck& d, double seconds, int station) {
    for (double t = 0; t < seconds; t += .05) { x.now.second += .05; x.tick(.05); d.tick(x, .05, station); }
}
static std::string say(const std::wstring& w) {
    std::string s;
    for (wchar_t c : w) s += c < 128 ? char(c) : '?';
    return s;
}
int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    Exchange x;
    x.now.day = almanac::day_of(4, 1); x.now.second = 11 * 3600.;
    stock(x);
    expect(x.s.deck == 1 && guarded(x, 0) && !guarded(x, 4), "three cassettes: one with its tabs broken out");
    // the same second twice, by two listeners
    {
        Programme a, b; bool same = true; double ia, ib; int kinds = 0; std::string what;
        for (double t = 1000; t < 1000 + 3 * kBlock; t += .5) {
            const Piece p = a.at(x, KINGSMERE, t, context(x), ia);
            const Piece& q = b.at(x, KINGSMERE, t, context(x), ib);
            same = same && p.kind == q.kind && p.id == q.id && p.en == q.en && ia == ib && ia >= 0 &&
                   ia < p.length + 1e-9;
            kinds |= 1 << p.kind;
            if (p.kind == Piece::Speech && say(p.en) != what) {
                what = say(p.en);
                printf("       %7.1f %s\n", t, what.c_str());
            }
        }
        expect(same, "two radios in one town say the same thing");
        expect((kinds & (1 << Piece::Music)) && (kinds & (1 << Piece::Speech)), "music and talk", kinds);
        // A year of it, an hour at a time: every three minutes full, nobody cut off, nothing said that belongs to another day.
        int holes = 0, wrong = 0, blocks = 0, shows = 0;
        std::set<std::wstring> said; std::set<int> on;
        double talk = 0, all = 0;
        Exchange y;
        Programme p;
        for (int day = 0; day < 365; ++day) for (int hour = 0; hour < 24; hour += 1 + day % 3) {
            Ctx c; c.day = day; c.hour = hour; c.rain = (day * 7 + hour) % 5 == 0;
            c.told = day % 9 == 0 ? unsigned(1 + (day + hour) % (kRoads - 1)) << 16 | unsigned(1 + (day * 3 + hour) % 114) << 20 : 0;
            const double from = kBlock * (day * 24 + hour);
            double into = 0, t = 0;
            ++blocks;
            on.insert(show(day, hour).number);
            while (t < kBlock - .01) {
                const Piece& q = p.at(y, KINGSMERE, from + t, c, into);
                if (q.kind == Piece::Quiet || q.length < .3 || into > .02) { ++holes; break; }
                if (q.kind == Piece::Speech) { said.insert(q.en); talk += q.length; if (q.en.empty() || q.ko.empty() || q.en.find(L'{') != std::wstring::npos || q.ko.find(L'{') != std::wstring::npos) { if (!wrong++) printf("       %d/%d: %s\n", day, hour, say(q.en).c_str()); } }
                if (q.kind == Piece::Speech && day != almanac::day_of(5, 26) && q.en.find(L"thousand rubber ducks") != std::wstring::npos) ++wrong;
                t = q.from + q.length + .005;
            }
            all += kBlock;
            if (t > kBlock + 6) ++holes;
        }
        shows = int(on.size());
        printf("       %d blocks, %zu different sentences, %.0f %% talk, %d programmes\n", blocks, said.size(), 100 * talk / all, shows);
        expect(!holes, "no hole in a year of the air", holes);
        expect(!wrong, "nothing on the wrong day, nothing half said", wrong);
        expect(said.size() > 260, "most of the table is used", double(said.size()));
        const Piece& n = a.at(x, UNDERTOW, 1000, context(x), ia);
        expect(n.kind == Piece::Carrier, "Undertow is silent by day");
        x.now.second = 22 * 3600.;
        const Piece& u = a.at(x, UNDERTOW, 1010, context(x), ia);
        expect(u.kind != Piece::Carrier || ia < 2, "and not by night");
        x.now.second = 11 * 3600.;
    }
    Deck d;
    // Mr Pell's cassette: it plays, it does not record
    expect(!d.press(x, tape::Key::Rec) && d.state() == Deck::Stopped, "the record key is blocked by the little hole");
    d.press(x, tape::Key::Play); run(x, d, 8, HISS);
    expect(d.out().piece && d.out().piece->kind == Piece::Speech &&
               say(d.out().piece->en).find("fourth of June") != std::string::npos,
        "Mr Pell, testing");
    expect(d.out().speed == 1 && d.out().hiss == 1, "at speed, with hiss");
    const Mechanics m0 = d.mechanics(x);
    d.press(x, tape::Key::Forward);
    run(x, d, 5, HISS);
    const Mechanics m1 = d.mechanics(x);
    expect(m1.right > m0.right && m1.left < m0.left &&
               std::fabs(m1.left * m1.left + m1.right * m1.right - m0.left * m0.left - m0.right * m0.right) < 1e-4,
        "tape goes from one reel to the other", m1.right);
    run(x, d, 14, HISS);
    expect(d.state() == Deck::Stopped && x.s.deck_at == float(kSideLength), "at the end the key jumps up", x.s.deck_at);
    // turned over: what was the end is now the start
    d.press(x, tape::Key::Stop);
    expect(d.open(), "stop once more opens the lid");
    d.insert(x, 1, 1);
    expect(x.s.deck_at == 0, "turned over at the end, one is at the beginning");
    // an empty one, off the radio
    d.insert(x, 3, 0);
    d.lid(x, false);
    d.press(x, tape::Key::Rec);
    expect(d.state() == Deck::Recording, "an empty cassette records");
    const double air0 = x.s.air; run(x, d, 64, KINGSMERE);
    expect(side_in(x)->used >= 1 && std::fabs(side_in(x)->cut[0].at - kLeader) < .06 &&
               std::fabs(side_in(x)->cut[0].air - air0 - kLeader) < .1,
        "the clear leader records nothing", side_in(x)->cut[0].at);
    d.press(x, tape::Key::Pause);
    expect(d.state() == Deck::Ready, "pause holds it");
    run(x, d, 20, KINGSMERE);
    const float at = x.s.deck_at;
    run(x, d, 1, KINGSMERE);
    expect(x.s.deck_at == at, "and the reels stand still");
    d.press(x, tape::Key::Pause);
    run(x, d, 10, KINGSMERE);
    d.press(x, tape::Key::Stop);
    expect(side_in(x)->used >= 2, "a join", side_in(x)->used);
    // what comes back is what was on
    {
        Programme live; bool same = true; double worst = 0;
        d.press(x, tape::Key::Rewind); run(x, d, 6, HISS); expect(x.s.deck_at == 0, "rewound to the clear end");
        d.press(x, tape::Key::Play); run(x, d, .3, HISS);
        for (int i = 0; i < 1000; ++i) {
            run(x, d, .05, HISS);
            const double t = x.s.deck_at;
            if (t < kLeader + .1 || t > 60) continue;
            double into = 0; Exchange y; y.now = x.now;
            const Cut& c = side_in(x)->cut[0]; if (t >= c.at + c.length) continue;
            Ctx k; k.day = c.day; k.hour = c.hour & 63; k.told = c.told;
            const Piece& p = live.at(x, KINGSMERE, air0 + t, k, into);
            if (!d.out().piece || d.out().piece->kind != p.kind || d.out().piece->id != p.id) {
                same = false;
                continue;
            }
            worst = (std::max)(worst, std::fabs(d.out().into - into));
        }
        expect(same && worst < .12, "the tape says what the radio said, second for second", worst);
        d.press(x, tape::Key::Stop);
    }
    // over the middle of an old recording: two halves are left
    {
        Side& s = *side_in(x);
        const int before = s.used;
        float total = 0;
        for (int i = 0; i < s.used; ++i) total += s.cut[i].length;
        x.s.deck_at = 20; d.press(x, tape::Key::Rec); run(x, d, 5, STREET); d.press(x, tape::Key::Stop);
        float now = 0;
        bool sorted = true;
        for (int i = 0; i < s.used; ++i) {
            now += s.cut[i].length;
            if (i) sorted = sorted && s.cut[i].at >= s.cut[i - 1].at + s.cut[i - 1].length - .06f;
        }
        expect((s.used == before + 2 || s.used == before + 3) && sorted && std::fabs(now - total) < .15f,
            "five seconds of street in the middle of a tune", s.used);
        for (const auto& w : contents(x, 4)) printf("       %s\n", say(w).c_str());
        expect(say(label(x, 4)).find("off the radio") == 0, "its label");
    }
    // a record she picks herself: every radio has it, and the tape that runs
    {
        Exchange y;
        y.now.day = almanac::day_of(4, 1); y.now.second = 14 * 3600.;
        stock(y);
        Deck e;
        Programme a, b;
        double ia, ib;
        y.s.air = 180 * 90 + 50;
        expect(wish(y, 4) && !wish(y, 2), "one record at a time");
        const double from = y.wish.from, all = wish_length(4, y.wish.way);
        expect(from > y.s.air && from < y.s.air + 12, "after the sentence", from - y.s.air);
        e.lid(y, true); e.insert(y, 3, 0); e.lid(y, false);
        y.s.deck_at = 10;
        e.press(y, tape::Key::Rec);
        bool same = true, tune = false;
        std::string words;
        while (y.s.air < from + all + 4) {
            run(y, e, .5, KINGSMERE);
            const Piece p = a.at(y, KINGSMERE, y.s.air, context(y), ia);
            const Piece& q = b.at(y, KINGSMERE, y.s.air, context(y), ib);
            same = same && p.kind == q.kind && p.en == q.en;
            const double t = y.s.air - from;
            if (t > 12 && t < 60) tune = tune || (p.kind == Piece::Music && (p.id & 255) == 4);
            if (t > 0 && t < all && p.kind == Piece::Speech && say(p.en) != words) { words = say(p.en); printf("       %s\n", words.c_str()); }
        }
        expect(same && tune, "on every radio");
        e.press(y, tape::Key::Stop);
        expect(wish(y, 2), "and then another");
        y.wish.record = -1;
        const Side& s = *side_in(y);
        bool kept = false;
        for (int i = 0; i < s.used; ++i) kept = kept || (s.cut[i].station == WISH + 4 && std::fabs(s.cut[i].length - all) < .6);
        expect(kept, "the tape has it", s.used);
        y.s.deck_at = float(10 + (from - (180 * 90 + 50)) + 30);
        e.press(y, tape::Key::Play);
        run(y, e, .6, HISS);
        expect(e.out().piece && e.out().piece->kind == Piece::Music && (e.out().piece->id & 255) == 4, "and plays it");
    }
    // so many joins no side holds: still sound
    {
        for (int i = 0; i < 60; ++i) {
            x.s.deck_at = float(10 + (i * 37) % 250);
            d.press(x, tape::Key::Rec);
            run(x, d, .3, i % 2 ? STREET : KINGSMERE);
            d.press(x, tape::Key::Stop);
        }
        expect(side_in(x)->used <= kCuts, "never more cuts than there is room for", side_in(x)->used);
        seal(x.s);
        expect(sound(x.s), "and the store is still sound");
    }
    // Derek's second side: six tones near the end
    {
        d.lid(x, true);
        d.insert(x, 2, 1);
        d.lid(x, false);
        x.s.deck_at = 243;
        d.press(x, tape::Key::Play);
        std::wstring got;
        for (int i = 0; i < 500 && got.empty(); ++i) {
            run(x, d, .05, HISS);
            if (d.out().piece && d.out().piece->kind == Piece::Tones) got = d.out().piece->en;
        }
        expect(got == L"960377", "Derek's number is on the tape", x.s.deck_at); d.press(x, tape::Key::Stop);
    }
    // Undertow plays hers
    {
        for (const auto* n : {"High Street", "Cheap Street", "The Walls"}) (void)n;
        std::vector<Exchange::Box> b = {{194.8f, 326.7f}, {158.8f, 293.2f}, {185.8f, 344.5f}}; x.place_boxes(b);
        x.set(Flag::UNDERTOW);
        d.lid(x, true);
        d.insert(x, 0, 0);
        expect(x.drop_tape(x.drop_box(), 4), "left behind the directory");
        x.now.second = 21 * 3600. + 5; x.tick(.05); expect(x.s.tape_air > 0, "nine o'clock");
        Programme r;
        double into;
        const Piece intro = r.at(x, UNDERTOW, x.s.tape_air + 2, context(x), into);
        expect(intro.kind == Piece::Speech && say(intro.en).find("directory") != std::string::npos,
            "Undertow introduces it");
        Programme q; int same = 0, all = 0;
        for (double t = 0; t < used_length(x.s.side[4]) - kLeader; t += .7) {
            const Piece p = r.at(x, UNDERTOW, x.s.tape_air + 8 + t, context(x), into); ++all;
            for (int i = 0; i < x.s.side[4].used; ++i) {
                const Cut& c = x.s.side[4].cut[i];
                if (kLeader + t < c.at || kLeader + t >= double(c.at) + c.length) continue;
                Ctx k;
                k.day = c.day;
                k.hour = c.hour & 63;
                k.told = c.told;
                double j;
                const Piece& w = q.at(x, c.station, c.air + kLeader + t - c.at, k, j);
                same += w.kind == p.kind && std::fabs(j - into) < 1e-6;
            }
        }
        expect(same > 20 && same <= all, "every car in Kingsmere hears her tape, joins and all", same);
    }
    // What he says of the roads is so.
    {
        const int street = city::street_by_name("High Street");
        const auto& row = city::kStreet[street];
        const short* const p = city::kStreetPoint[row.first + row.count / 2];
        roadnews::Watcher w;
        std::vector<roadnews::Car> cars;
        for (int i = 0; i < 7; ++i) cars.push_back({p[0] / 16.f + .02f * float(i), p[1] / 16.f, 10});
        int own = -1, cross = -1;
        city::streets_at(p[0] / 16.f, p[1] / 16.f, own, cross);
        roadnews::Now n;
        for (int i = 0; i < 30; ++i) n = w.step(cars.data(), 7, nullptr, nullptr, false);
        expect(n.road == Clear, "seven at a red lamp are no news");
        for (int i = 0; i < 30; ++i) n = w.step(cars.data(), 7, nullptr, nullptr, true);
        expect(n.road == Queue && n.street == own + 1, "seven who have stood for a minute are");
        for (auto& c : cars) c.speed = 900;
        n = w.step(cars.data(), 7, nullptr, nullptr, true);
        expect(n.road == Ice, "they drive on: no queue, but ice");
        const float far_[2] = {260, -190};
        n = w.step(cars.data(), 7, far_, nullptr, false);
        expect(n.road == Broken && n.street == roadnews::kCountry + 1, "somebody has broken down on the A37");
        Exchange y;
        stock(y);
        y.now.day = almanac::day_of(6, 10); y.now.second = 17.5 * 3600;
        y.air.road = n.road; y.air.road_street = n.street;
        Programme q;
        bool en = false, ko_ = false;
        for (double t = 0; t < 4 * kBlock; t += 1) { double into; const Piece& s = q.at(y, KINGSMERE, 90000 + t, context(y), into); en = en || s.en.find(L"A37") != std::wstring::npos; ko_ = ko_ || s.ko.find(L"A37") != std::wstring::npos; }
        expect(en && ko_, "and the wireless says so");
    }
    printf("RESULT %s (%d bad)\n", bad ? "FAIL" : "ALL PASS", bad);
    return bad != 0;
}
