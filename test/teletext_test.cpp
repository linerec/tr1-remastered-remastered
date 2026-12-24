// Offline test for teletext.cpp. teletext_test shot OUT.bmp M/D HH:MM keys... draws a screen: keys as Set::press, '_'
// waits a second, '.' a tenth.
#include "../src/teletext.h"
#include "../src/almanac.h"
#include "../src/city_address.h"
#include <cmath>
#include <cstdio>
#include <cstring>
using namespace trmod;
using namespace trmod::exchange;
using namespace trmod::teletext;
static int bad = 0;
static void expect(bool ok, const char* what, double got = 0) {
    if (!ok || got) printf("%s %-78s %.3f\n", ok ? "ok  " : "BAD ", what, got);
    else printf("ok   %s\n", what);
    bad += !ok;
}
static void town(Exchange& x) {
    std::vector<Exchange::Box> b = {{194.8f, 326.7f}, {158.8f, 293.2f}, {185.8f, 344.5f}, {254.f, 197.7f}};
    x.place_boxes(b);
}
static void save(const char* path, const std::vector<uint32_t>& px) {
    FILE* o = nullptr;
    if (fopen_s(&o, path, "wb") || !o) return;
    const uint32_t n = kWide * kHigh * 4;
    uint8_t h[54] = {'B', 'M'};
    const uint32_t v[] = {54 + n, 0, 54, 40, uint32_t(kWide), uint32_t(kHigh), 1 | 32 << 16, 0, n, 0, 0, 0, 0};
    memcpy(h + 2, v, sizeof v);
    fwrite(h, 1, 54, o);
    for (int y = kHigh - 1; y >= 0; --y)
        for (int x = 0; x < kWide; ++x) {
            const uint32_t p = px[size_t(y) * kWide + x];
            const uint8_t q[4] = {uint8_t(p >> 16), uint8_t(p >> 8), uint8_t(p), 255};
            fwrite(q, 1, 4, o);
        }
    fclose(o);
}
int main(int argc, char** a) {
    Exchange x;
    town(x);
    x.now.day = almanac::day_of(4, 2); x.now.second = 15.2 * 3600;
    if (argc > 3 && !strcmp(a[1], "shot")) {
        int m = 4, d = 2, h = 15, mi = 0;
        sscanf_s(a[3], "%d/%d", &m, &d); if (argc > 4) sscanf_s(a[4], "%d:%d", &h, &mi);
        x.now.day = almanac::day_of(m, d); x.now.second = h * 3600. + mi * 60;
        Set s; s.quality = 1;
        for (int i = 5; i < argc; ++i) {
            if (!strcmp(a[i], "rain")) { x.air.rain = .9f; x.air.wet = 1; continue; }
            if (!strcmp(a[i], "events")) {
                x.happened(Event::Swim, city::street_by_name("Bankside"));
                x.now.second += 700;
                x.happened(Event::Crash, city::street_by_name("Dock Road"));
                x.now.second += 700;
                x.happened(Event::BoxRang, 1);
                continue;
            }
            if (!strcmp(a[i], "poor")) { s.quality = .45; continue; }
            if (!strcmp(a[i], "played")) { x.set(Flag::PLAYED); continue; }
            for (const char* k = a[i]; *k; ++k) {
                const int n = *k == '_' ? 20 : *k == '.' ? 2 : 0;
                if (!n) s.press(*k);
                for (int j = 0; j < n; ++j) {
                    x.now.second += .05;
                    s.tick(x, .05);
                }
            }
        }
        std::vector<uint32_t> px(size_t(kWide) * kHigh);
        s.paint(x, px.data());
        save(a[2], px);
        return 0;
    }
    // every page of every fifth day fits, and is not empty
    int pages = 0, empty = 0;
    for (int day = 0; day < 365; day += 3) for (int k = 0; k < 3; ++k) {
            x.now.day = day;
            x.now.second = (6 + k * 7) * 3600.;
            x.air.rain = float(day % 4) * .3f;
            x.air.snow = day % 7 ? 0.f : .5f;
            if (day % 5 == 0) {
                x.happened(Event(1 + day / 5 % 15), day % 4);
                x.set(Flag::PLAYED); }
            for (int p = 100; p < 900; ++p)
                for (int s = 0; s < subpages(x, p); ++s) {
                    const int was = overflowed;
                    const Grid g = compose(x, p, s);
                    ++pages;
                    int ink = 0;
                    for (const auto& r : g.c)
                        for (uint8_t c : r) ink += c > 32;
                    if (ink < 30 && p != 888) {
                        ++empty;
                        printf("  page %d/%d is empty\n", p, s);
                    }
                    if (overflowed != was) {
                        static std::string last;
                        if (overflowing != last)
                            printf("  page %d/%d of day %d runs over by %d: %s\n", p, s, day, overflowed - was,
                                overflowing.c_str());
                        last = overflowing;
                    }
                }
    }
    expect(!empty, "every page has something on it", pages);
    expect(!overflowed, "and everything fits in forty columns", overflowed);
    // waiting: never at once, never longer than a round
    x = Exchange(); town(x); x.now.day = almanac::day_of(4, 2); x.now.second = 40000;
    double worst = 0, sum = 0; int n = 0;
    for (int from = 0; from < 20; ++from) for (int p : {101, 300, 407, 700}) {
            Set s;
            for (int i = 0; i < from * 7; ++i) s.tick(x, .05);
            s.press('t');
            for (int i = 0; i < 400; ++i) s.tick(x, .05);
            char t[4];
            snprintf(t, sizeof t, "%d", p);
            for (int i = 0; i < 3; ++i) {
                s.press(t[i]);
                s.tick(x, .2); }
            double w = 0;
            while (s.waiting() && w < 60) {
                s.tick(x, .05);
                w += .05;
            }
            worst = (std::max)(worst, w);
            sum += w;
            ++n;
            if (s.shown() != p) printf("  page %d never came\n", p);
    }
    expect(worst < 16.5 && worst > 9, "a page takes at most one round of the transmitter", worst);
    expect(sum / n > 4, "and about half of one", sum / n);
    {
        Set s;
        s.press('t');
        for (int i = 0; i < 60; ++i) s.tick(x, .05);
        s.press('2');
        s.press('3');
        s.press('1');
        for (int i = 0; i < 800; ++i) s.tick(x, .05);
        expect(s.waiting(), "a page nobody wrote never comes, and nothing says so");
    }
    {
        Set s;
        s.press('t');
        s.press('4');
        s.press('0');
        s.press('7');
        std::string seen;
        for (int i = 0; i < 2000; ++i) {
            s.tick(x, .05);
            if (!s.waiting() && s.shown() == 407) {
                const char c = char('1' + s.sub());
                if (seen.empty() || seen.back() != c) seen += c;
            }
        }
        expect(seen.size() >= 4, "page 407 turns by itself", double(seen.size()));
        s.press('h');
        const int at = s.sub();
        for (int i = 0; i < 900; ++i) s.tick(x, .05);
        expect(s.sub() == at, "HOLD holds it");
    }
    {
        x.now.day = almanac::day_of(3, 29);
        Set s;
        s.channel = 5;
        expect(s.snow(x), "no fifth channel on the Saturday");
        x.now.day = almanac::day_of(3, 30);
        x.now.second = 17.9 * 3600;
        expect(s.snow(x), "nor on Sunday before six");
        x.now.second = 18.01 * 3600;
        expect(!s.snow(x), "and then there it is");
    }
    {
        x.now.day = almanac::day_of(4, 9);
        x.now.second = 3600;
        Set s;
        expect(s.closed(x), "one in the morning: nothing on");
        s.channel = 4;
        expect(!s.closed(x), "but the sea");
        x.now.day = almanac::day_of(11, 20);
        s.channel = 1;
        expect(!s.closed(x), "after 8 November it never stops");
    }
    {
        x.now.day = almanac::day_of(4, 9);
        x.now.second = 50000;
        Set s;
        std::vector<uint32_t> px(size_t(kWide) * kHigh);
        s.paint(x, px.data());
        s.press('t');
        for (int i = 0; i < 400; ++i) s.tick(x, .05);
        s.paint(x, px.data());
        bool eight = true;
        for (uint32_t p : px)
            for (int c = 0; c < 24; c += 8) eight = eight && ((p >> c & 255) == 0 || (p >> c & 255) == 255);
        expect(eight, "eight colours and no ninth");
    }
    {
        x.happened(Event::BoxRang, 1);
        const Story s = headline(x, 0);
        expect(s.title == "NOBODY ANSWERS" && s.body[0].find("Cheap Street") != std::string::npos,
            "what happened in the street is on page 102");
    }
    {                                                      // a cassette from the video shop: one channel more, and only then
        Set s;
        s.press('0'); expect(s.channel == 1, "without a cassette there is nothing on 0");
        for (int i = 0; i < 5; ++i) s.press('+');
        expect(s.channel == 1, "five channels, round and round");
        s.cassette(3);
        s.press('-'); expect(s.video() && s.saying(x).empty(), "with one the recorder is the sixth");
        for (int i = 0; i < 40; ++i) s.tick(x, .05);
        s.press('+'); s.tick(x, 1);
        const bool holds = s.film_at > 1.9 && s.film_at < 2.1;
        s.press('0'); s.tick(x, .5);
        expect(holds && s.film_at > 2.4, "it goes on where she left it");
        s.press('0'); expect(s.film_at == 0, "0 once more: from the beginning");
        static std::vector<uint32_t> f(320 * 240, 0xFF2080F0u);
        film_frame = [](int, double t, bool& over) -> const uint32_t* { over = t > 3; return over ? nullptr : f.data(); };
        std::vector<uint32_t> px(size_t(kWide) * kHigh);
        s.paint(x, px.data());
        expect(px[size_t(kWide) * 200 + 100] == 0xFF2080F0u, "its picture is on the screen");
        for (int i = 0; i < 80; ++i) s.tick(x, .05);
        s.paint(x, px.data());
        expect((px[size_t(kWide) * 200 + 100] >> 16 & 255) > 120, "and then the blue");
        s.cassette(-1); expect(s.channel == 1 && !s.video(), "taken out: a programme");
        film_frame = nullptr;
    }
    printf("RESULT %s (%d bad)\n", bad ? "FAIL" : "ALL PASS", bad);
    return bad != 0;
}
