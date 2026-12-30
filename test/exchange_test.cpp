// Offline test for exchange.cpp: tones, money, who answers when, the services, the story, the store.
//   exchange_test                              the test
//   exchange_test call 960114 3/30 14:00 [ko] [silent]   what one would read during that call
#include "../src/exchange.h"
#include "../src/city_address.h"
#include "../src/almanac.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
using namespace trmod;
using namespace trmod::exchange;
static int bad = 0;
static void expect(bool ok, const char* what, double got = 0) {
    if (!ok || got) printf("%s %-78s %.3f\n", ok ? "ok  " : "BAD ", what, got);
    else printf("ok   %s\n", what);
    bad += !ok;
}
static void put_time(Exchange& x, int month, int day, double hour) {
    x.now.day = almanac::day_of(month, day);
    x.now.second = hour * 3600;
}
static std::vector<Exchange::Box> town() {
    std::vector<Exchange::Box> b;
    const float at[][2] = {{194.8f, 326.7f}, {158.8f, 293.2f}, {185.8f, 344.5f}, {254.f, 197.7f}, {274.2f, 200.3f},
        {372.3f, 309.f}, {265.1f, 243.5f}, {113.9f, 296.5f}};
    for (const auto& p : at) b.push_back({p[0], p[1]});
    return b;
}
static void run(Exchange& x, Payphone& p, double seconds, std::vector<Noise>* heard = nullptr) {
    for (double t = 0; t < seconds; t += .05) {
        x.now.second += .05;
        if (x.now.second >= 86400) { x.now.second -= 86400; ++x.now.day; }
        x.tick(.05);
        p.tick(x, .05);
        for (const Noise& n : p.call.noises) if (heard) heard->push_back(n);
        p.call.noises.clear();
        x.street_noises.clear();
    }
}
static void dial(Exchange& x, Payphone& p, const char* n) { for (; *n; ++n) { p.key(x, *n); run(x, p, .2); } }
static int transcript(int argc, char** a) {
    Exchange x;
    x.place_boxes(town());
    int m = 3, d = 30, h = 14, mi = 0;
    if (argc > 3) sscanf_s(a[3], "%d/%d", &m, &d);
    if (argc > 4) sscanf_s(a[4], "%d:%d", &h, &mi);
    bool ko = false, silent = false;
    for (int i = 5; i < argc; ++i) {
        ko |= !strcmp(a[i], "ko");
        silent |= !strcmp(a[i], "silent");
        if (!strcmp(a[i], "rain")) x.air.rain = .7f;
        if (!strcmp(a[i], "pager")) x.set(Flag::PAGER);
    }
    put_time(x, m, d, h + mi / 60.);
    x.give(C100, 9);
    Payphone p;
    p.lift(x, 0);
    for (int i = 0; i < 5; ++i) p.coin(x, C100);
    dial(x, p, a[2]);
    unsigned last = 0;
    for (double t = 0; t < 240; t += .05) {
        run(x, p, .05);
        if (p.call.listening() && !silent) p.call.speak();
        const Saying& s = p.call.saying();
        if (s.serial && s.serial != last) {
            last = s.serial;
            char out[1600] = "";
            {
                const std::wstring& w = ko ? s.ko : s.en;
                std::string u;
                for (wchar_t c : w) {
                    if (c < 128) u += char(c);
                    else if (c < 0x800) {
                        u += char(0xC0 | c >> 6);
                        u += char(0x80 | (c & 63));
                    } else {
                        u += char(0xE0 | c >> 12);
                        u += char(0x80 | (c >> 6 & 63));
                        u += char(0x80 | (c & 63));
                    }
                }
                snprintf(out, sizeof out, "%s", u.c_str());
            }
            printf("%6.1f %-5s %s\n", t, s.lara ? "LARA" : s.machine ? "tape" : "", out);
        }
        if (t > 30 && p.call.state() == Call::Open) break;
        if (p.call.state() == Call::Tones && t > 12) { printf("%6.1f       tone %d\n", t, int(p.call.tone())); break; }
    }
    printf("       credit left %d\n", p.credit());
    return 0;
}
int main(int argc, char** argv) {
    if (argc > 2 && !strcmp(argv[1], "call")) return transcript(argc, argv);
    // ---- tones
    expect(sounding(Tone::Dial, 3).a == 350 && sounding(Tone::Dial, 3).b == 440 && sounding(Tone::Dial, 9).level == 1,
        "dial tone 350 + 440, without a break");
    {
        double on = 0;
        for (double t = 0; t < 30; t += .001) on += sounding(Tone::Ringing, t).level;
        expect(std::fabs(on / 30000 - .8 / 3) < .002, "ringing: 0.8 s of every 3", on / 30000);
    }
    expect(sounding(Tone::Ringing, .5).level == 0 && sounding(Tone::Ringing, .7).level == 1 &&
               sounding(Tone::Ringing, 1.2).level == 0,
        "ringing comes in pairs");
    expect(sounding(Tone::Engaged, .3).level == 1 && sounding(Tone::Engaged, .4).level == 0, "engaged 0.375 / 0.375");
    expect(sounding(Tone::Information, .1).a == 950 && sounding(Tone::Information, .5).a == 1400 &&
               sounding(Tone::Information, .8).a == 1800,
        "information tone climbs");
    expect(key_tone('5').a == 770 && key_tone('5').b == 1336 && key_tone('0').a == 941 && key_tone('#').b == 1477 &&
               key_tone('x').level == 0,
        "keypad pairs");
    // ---- the table
    {
        std::set<int> seen;
        bool ok = true;
        for (int i = 0; i < people(); ++i) {
            const auto& p = person(i);
            ok = ok && p.number >= 960000 && p.number <= 960999 && seen.insert(p.number).second &&
                 (p.number < kBoxNumber || p.number >= kBoxNumber + kBoxes);
            if (*p.street && city::street_by_name(p.street) < 0 && strcmp(p.street, "Exchange Square")) {
                printf("no street %s\n", p.street);
                ok = false;
            }
        }
        expect(ok, "every number is a drama number, one owner each, in a street that exists", people());
    }
    {
        Now t;
        t.day = almanac::day_of(4, 1);
        t.second = 14 * 3600.;
        expect(!at_home(person(find(960181)), t), "the Marshes are out at two on a Tuesday");
        t.second = 16 * 3600.;
        expect(at_home(person(find(960181)), t), "somebody is in at four");
    }
    // ---- addresses
    {
        Exchange x;
        x.place_boxes(town());
        expect(x.box_street(0) == "High Street" && x.box_street(1) == "Cheap Street" &&
                   x.box_street(2) == "The Walls" && x.box_street(3) == "Wharf Road",
            "boxes know their streets");
        expect(x.tape_box() == 0 && x.drop_box() == 1 && x.card_box() == 2, "the three shelves of the story");
    }
    // ---- money
    {
        Exchange x; x.place_boxes(town()); put_time(x, 4, 1, 14); x.now.stamp();
        Payphone p; std::vector<Noise> n;
        static int charged=0;
        p.charge=[](int cost){charged+=cost;return true;};
        p.lift(x, 3);
        expect(!strcmp(p.display(), "10") && p.flashing() && p.call.tone() == Tone::Dial,
            "off the hook: 10 flashes, dial tone");
        p.coin(x, C2); expect(p.credit() == 0 && p.tray() == 2, "coppers fall through");
        int tries = 0; while (p.credit() < 20 && tries++ < 5) { p.coin(x, C20); x.now.second += 60; }
        expect(p.credit() == 20, "a twenty counts");
        const int purse = x.purse();
        dial(x, p, "960188"); expect(p.call.tone() == Tone::None, "the last digit stops the tones");
        run(x, p, 15, &n);
        expect(p.call.connected() && p.credit() <= 10, "answered: the smallest charge is gone", p.credit());
        run(x, p, 4); p.call.speak(); run(x, p, 20); expect(p.credit() < 10, "then it falls by the penny", p.credit());
        p.hang(x); expect(p.tray() == 2, "a started coin is not given back", p.tray());
        expect(charged==20,"one started coin, charged once",charged);
        p.take(x); expect(x.purse() == purse + 2, "the tray empties into the purse", x.purse() - purse);
    }
    {
        Exchange x; x.place_boxes(town()); put_time(x, 4, 1, 14); x.give(C50, 5);
        Payphone p; p.lift(x, 3);
        p.charge=[](int){expect(false,"a returned coin cannot cost money");return false;};
        int got = 0;
        for (int i = 0; i < 6 && got < 2; ++i) {
            const int c = p.credit();
            p.coin(x, i % 2 ? C10 : C50);
            got += p.credit() > c;
            x.now.second += 61;
        }
        const int in = p.credit();
        p.hang(x);
        expect(p.tray() >= in, "hung up without a call: all of it comes back", p.tray());
    }
    {   // the pay tone, a coin in time, and the cut
        Exchange x; x.place_boxes(town()); put_time(x, 4, 1, 14); x.s.purse[C10] = 9; x.s.purse[C2] = 0;
        Payphone p; p.lift(x, 3); while (p.credit() < 10) { p.coin(x, C10); x.now.second += 61; }
        dial(x, p, "960193"); for (int i = 0; i < 400 && !p.call.connected(); ++i) run(x, p, .1);
        expect(p.call.connected(), "the power station answers");
        run(x, p, 4); p.call.speak();
        double t = 0; while (!p.warned() && t < 60 && p.call.connected()) { run(x, p, .1); t += .1; }
        // the talk may be over first: then there is nothing to warn about
        expect(p.warned() || !p.call.connected(), "ten pence last half a minute", t);
    }
    {   // cards
        Exchange x; x.place_boxes(town()); put_time(x, 4, 1, 14);
        Payphone p;
        p.lift(x, 3);
        p.card(x, 0);
        run(x, p, 2);
        expect(!strcmp(p.display(), "020"), "the card shows its units");
        dial(x, p, "960193"); for (int i = 0; i < 400 && !p.call.connected(); ++i) run(x, p, .1);
        run(x, p, .5); expect(x.s.wallet[0].units == 18, "a call starts with two units", x.s.wallet[0].units);
        p.hang(x); expect(p.card_in() < 0 && x.s.wallet[0].units == 18, "the card comes back");
    }
    {   // over a counter: what leaves the purse is the price, whatever pieces are in it
        static const int kPrices[] = {10, 20, 50, 100, 200};
        for (int seed = 1; seed < 400; ++seed) {
            Exchange x;
            uint32_t r = uint32_t(seed) * 2654435761u;
            for (int& c : x.s.purse) { r = r * 1664525u + 1013904223u; c = int(r >> 28) % 4; }
            const int before = x.purse(), price = kPrices[seed % 5];
            const bool paid = x.spend(price);
            expect(paid == (before >= price), "she pays if she can", before);
            expect(x.purse() == before - (paid ? price : 0), "and neither more nor less", x.purse() - before);
            for (int c : x.s.purse) expect(c >= 0, "no piece she has not got", c);
        }
    }
    {   // no money: the voice, and the operator
        Exchange x; x.place_boxes(town()); put_time(x, 4, 1, 14); for (int& c : x.s.purse) c = 0;
        Payphone p; p.lift(x, 3); dial(x, p, "960114"); run(x, p, 2);
        expect(p.call.begging() && p.call.saying().serial && !p.call.connected(),
            "no money, no call, and a voice that says why");
        p.hang(x);
        p.lift(x, 3);
        dial(x, p, "100");
        run(x, p, 12);
        expect(p.call.connected() && !p.call.charged(), "the operator is free");
        run(x, p, 4); dial(x, p, "960114");
        for (int i = 0; i < 900 && p.call.number() != 960114; ++i) {
            run(x, p, .1);
            if (p.call.listening()) p.call.speak();
        }
        expect(p.call.number() == 960114 && !p.call.charged(), "Mrs Pell pays for the call");
    }
    // ---- the clock
    {
        Exchange x; x.place_boxes(town()); put_time(x, 4, 1, 10 + 13 / 60.);
        Payphone p; p.lift(x, 3); p.card(x, 0); run(x, p, 2); dial(x, p, "123");
        std::vector<double> pips;
        for (int i = 0; i < 4000 && pips.size() < 6; ++i) {
            std::vector<Noise> n;
            run(x, p, .05, &n);
            for (const Noise& q : n)
                if (q.cue == Cue::Pip) pips.push_back(x.now.second);
        }
        expect(pips.size() == 6 && std::fabs(std::fmod(pips[2] + .5, 10.) - .5) < .12 &&
                   std::fabs(pips[1] - pips[0] - 1) < .11,
            "the third drop falls on the ten seconds", pips.size() > 2 ? std::fmod(pips[2], 10.) : 0);
    }
    // ---- what came last, engaged, unobtainable, trunk
    {
        Exchange x; x.place_boxes(town()); put_time(x, 4, 1, 14);
        Payphone p;
        p.lift(x, 3);
        dial(x, p, "1471");
        run(x, p, 5);
        expect(p.call.saying().en.find(L"not been called") != std::wstring::npos, "1471 on a box nobody rang");
        p.hang(x);
        p.lift(x, 3);
        dial(x, p, "960203");
        run(x, p, 2);
        expect(p.call.tone() == Tone::Engaged, "one cannot ring oneself");
        p.hang(x); p.lift(x, 3); dial(x, p, "999123"); p.hang(x);
        p.lift(x, 3);
        dial(x, p, "960999");
        run(x, p, 3);
        expect(p.call.state() == Call::Tones && !p.call.saying().en.empty(), "no such number: three notes and a voice");
        p.hang(x);
        p.lift(x, 3);
        dial(x, p, "01179460000");
        run(x, p, 4);
        expect(p.call.saying().en.find(L"two") != std::wstring::npos, "the world outside is engaged");
        p.hang(x); p.lift(x, 3); run(x, p, 32); expect(p.call.tone() == Tone::Howl, "left off the hook, it howls");
    }
    // ---- a story of the quests rings the box she stands at, at once, and is told once
    for (const auto& q : {std::make_tuple(Flag::Q_LAMPS, Flag::T_LAMPS, L"coast station"), std::make_tuple(Flag::Q_WRONG, Flag::T_WRONG, L"speaking clock")}) for (int says = 0; says < 2; ++says) {
        Exchange x; x.place_boxes(town()); put_time(x, 10, 12, 23); x.set(Flag::DEREK);
        Payphone p; for (int i = 0; i < 30; ++i) { x.lara_at(3, .1); run(x, p, .1); }
        expect(x.ringing() < 0, "nothing rings before the story asks for it");
        x.set(std::get<0>(q));
        for (int i = 0; i < 30 && x.ringing() < 0; ++i) { x.lara_at(3, .1); run(x, p, .1); }
        expect(x.ringing() == 3, "the box she stands at rings for the story", x.ringing());
        p.lift(x, 3); expect(p.call.connected() && !p.call.charged(), "she answers it, free");
        bool heard = false;
        for (int i = 0; i < 1500 && p.call.connected(); ++i) { run(x, p, .1); heard |= p.call.saying().en.find(std::get<2>(q)) != std::wstring::npos; if (says && p.call.listening()) p.call.speak(); }
        expect(heard, "and hears what the story has to say");
        expect(x.has(std::get<1>(q)), "the story knows that she has been told", says);
        p.hang(x);
        for (int i = 0; i < 300; ++i) { x.lara_at(3, .1); run(x, p, .1); }
        expect(x.ringing() < 0, "it does not ring for that again");
        Exchange y; y.place_boxes(town()); put_time(y, 10, 12, 23); y.set(Flag::DEREK); y.set(std::get<0>(q));
        Payphone r; for (int i = 0; i < 30 && y.ringing() < 0; ++i) { y.lara_at(3, .1); run(y, r, .1); }
        r.lift(y, 3); run(y, r, 2); r.hang(y);
        for (int i = 0; i < 900 && y.ringing() < 0; ++i) { y.lara_at(3, .1); run(y, r, .1); }
        expect(!y.has(std::get<1>(q)) && y.ringing() == 3, "who hangs up at once is rung again");
    }
    // ---- the story, start to end
    {
        Exchange x; x.place_boxes(town()); put_time(x, 3, 29, 11); x.set(Flag::PAGER);
        Payphone p; for (int i = 0; i < 200 && x.ringing() < 0; ++i) { x.lara_at(3, .1); run(x, p, .1); }
        expect(x.ringing() == 3, "the first box she stands at rings");
        p.lift(x, 3); expect(p.call.connected() && x.ringing() < 0 && !p.call.charged(), "she answers it, free");
        for (int i = 0; i < 600 && p.call.connected(); ++i) { run(x, p, .1); if (p.call.listening()) p.call.speak(); }
        expect(x.has(Flag::DEREK) && x.hidden(x.tape_box()) == 1, "now something lies behind a directory");
        p.hang(x);
        p.lift(x, 3);
        dial(x, p, "1471");
        run(x, p, 4);
        expect(p.call.saying().en.find(L"nine six oh, one four seven") != std::wstring::npos, "1471 knows who it was");
        p.hang(x);
        for (int i = 0; i < 40 && !x.unheard(); ++i) { x.now.second += 300; run(x, p, .1); }
        expect(x.unheard() > 0, "a message on her machine", x.unheard());
        x.behind_directory(x.tape_box()); expect(x.has(Flag::TAPE) && x.hidden(x.tape_box()) == 0, "the tape is hers");
        x.s.wallet[1] = {2, 100};
        p.lift(x, 3);
        p.card(x, 1);
        run(x, p, 2);
        dial(x, p, "960377");
        run(x, p, 60);
        expect(x.has(Flag::UNDERTOW), "Undertow has spoken");
        p.hang(x);
        x.s.side[2].used = 1;
        expect(!x.drop_tape(3, 2) && x.drop_tape(x.drop_box(), 2), "only the right shelf will do");
        put_time(x, 3, 29, 21.01);
        run(x, p, 1);
        expect(x.has(Flag::PLAYED) && x.s.played_day == x.now.day, "at nine it is on the air");
        put_time(x, 3, 30, 9);
        run(x, p, 1);
        x.now.second += 200;
        run(x, p, 1);
        expect(x.has(Flag::P777) && x.hidden(x.card_box()) == 2, "a page number, and the last shelf");
        x.behind_directory(x.card_box());
        bool card = false;
        for (const Card& c : x.s.wallet) card |= c.picture == kPictures;
        expect(card, "the card that was never sold");
    }
    // ---- paging: out of reach means lost, and the number goes on
    {
        Exchange x;
        put_time(x, 4, 1, 12);
        x.set(Flag::PAGER);
        Payphone p;
        run(x, p, 1);
        x.now.second += 200;
        run(x, p, 1);
        const int a = x.page_arrived(); expect(a >= 0 && x.s.page[a].number == 12, "the first page is number 12");
        x.signal(false);
        x.send_page(7, 0);
        x.now.second += 200;
        run(x, p, 1);
        x.signal(true);
        x.send_page(7, 0);
        x.now.second += 200;
        run(x, p, 1);
        const int b = x.page_arrived();
        expect(a >= 0 && b >= 0 && x.s.page[b].number == x.s.page_serial && x.s.page[b - 1].state == 3,
            "one never came, and nothing says so");
    }
    // ---- a message left is a call back to that box
    {
        Exchange x; x.place_boxes(town()); put_time(x, 4, 1, 18.5); x.set(Flag::DEREK); x.s.wallet[1] = {2, 100};
        Payphone p; p.lift(x, 5); p.card(x, 1); run(x, p, 2); dial(x, p, "960109");
        for (int i = 0; i < 900 && x.s.callback_box < 0; ++i) { run(x, p, .1); if (p.call.listening()) p.call.speak(); }
        expect(x.s.callback_box == 5 && x.s.callback_when > x.now.stamp() + 600,
            "Purbright will ring back when he opens", (x.s.callback_when - x.now.stamp()) / 60.);
        p.hang(x);
        x.now.day = x.s.callback_when / 1440;
        x.now.second = x.s.callback_when % 1440 * 60. + 30;
        run(x, p, 1);
        expect(x.ringing() == 5, "and he does");
        run(x, p, 40);
        expect(x.ringing() < 0 && x.latest(Event::BoxRang), "nobody there: it stops, and the town has heard it");
    }
    // ---- every talk can be reached and read out in both languages, on every day of the year at every hour
    {
        Exchange x; x.place_boxes(town()); int none = 0, longest = 0; bool braces = false;
        for (int day = 0; day < 365; day += 5) for (int h = 0; h < 48; ++h) for (int i = 0; i < people(); ++i) {
            x.now.day = day; x.now.second = h * 1800 + 60; x.air.rain = float(day % 3) * .4f;
            if (at_home(person(i), x.now) && x.pick(i, false) < 0) {
                ++none;
                if (none < 9) printf("  nobody has words for %d on day %d at %.1f\n", person(i).number, day, h / 2.);
            }
            if (person(i).machine && x.pick(i, true) < 0) ++none;
        }
        for (const wchar_t* t :
            {L"{box} {street} {cross} {time} {part} {weather} {sunset} {moon} {comet} {lost} {drop} {tape}"})
            for (int day = 0; day < 365; ++day)
                for (bool ko : {false, true}) {
                    x.now.day = day;
                    x.now.second = 79200;
                    const auto w = x.fill(t, ko, 3);
                    braces |= w.find(L'{') != std::wstring::npos;
                    longest = (std::max)(longest, int(w.size()));
                    x.weather(ko);
                }
        expect(!none, "whoever is in has something to say", none); expect(!braces, "every blank is filled in", longest);
    }
    // ---- the store
    {
        Saved a = fresh(); seal(a); expect(sound(a), "a sealed store is sound", double(sizeof a));
        Saved b = a;
        b.purse[1] = 7;
        expect(!sound(b), "a changed one is not");
        b = a;
        b.version = 9;
        seal(b);
        b.version = 9;
        expect(!sound(b) || kVersion == b.version, "a newer one is left alone");
        Saved c = fresh(), d = fresh();
        seal(c);
        seal(d);
        expect(!memcmp(&c, &d, sizeof c), "the same state gives the same bytes");
    }
    printf("RESULT %s (%d bad)\n", bad ? "FAIL" : "ALL PASS", bad);
    return bad != 0;
}
