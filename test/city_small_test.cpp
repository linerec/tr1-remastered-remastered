// Small talk without a companion (src/city_small.h): the same topic for a question as small.py finds, conditions, Korean endings, and talks.
//   city_small_test [CITY.TRC CITIZENS.DAT [PAIRS.TXT | ko|en COUNT OUT.TXT]]       with the files: thousands of answers; with OUT: talks as text, to be read
#define _CRT_SECURE_NO_WARNINGS
#include <cstdio>
#include <algorithm>
#include <cstring>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>

#include "../src/city_data.h"
#include "../src/city_mind.h"
#include "../src/city_net.h"
#include "../src/city_people.h"
#include "../src/city_small.h"

using namespace trmod;
namespace {
int bad = 0;
#define CHECK(x) do { if (!(x)) { ++bad; std::printf("FAILED %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)
#include "city_small_cases.inl"

std::string utf8(const std::wstring& s) {
    std::string o;
    for (wchar_t c : s) {
        if (c < 0x80) o += char(c);
        else if (c < 0x800) { o += char(0xC0 | c >> 6); o += char(0x80 | (c & 63)); }
        else { o += char(0xE0 | c >> 12); o += char(0x80 | (c >> 6 & 63)); o += char(0x80 | (c & 63)); }
    }
    return o;
}
// What the words are for the test: one day, one hour, one weather.
struct Scene {
    std::vector<citizens::Place> places;
    minds::State state{};
    minds::Bond bond{};
    walkers::Line line;
    small::Now now;
};
void set(Scene& s, const citizens::Citizens& book, uint32_t who, int day, int minute, bool ko, unsigned dice) {
    s = Scene{std::move(s.places)};
    auto& n = s.now;
    n.citizen = who; n.day = day; n.minute = minute; n.ko = ko;
    n.rain = dice % 5 == 0; n.fog = dice % 11 == 1; n.hot = !n.rain && dice % 7 == 2;
    walkers::Line l[32];
    const int k = book.day(who, citizens::day_plan(day), l, 32);
    const float h = minute / 60.f;
    int at = 0;
    while (at + 1 < k && l[at + 1].from <= h) ++at;
    if (k) { s.line = l[at]; n.doing = &s.line; n.there = dice % 3 != 0; n.here = l[at].place; }
    n.at = s.places.data();
    s.state.need[minds::Food] = uint8_t(dice % 97); s.state.need[minds::Rest] = uint8_t(dice / 7 % 97); s.state.mood = uint8_t(dice / 11 % 8);
    s.bond.last = -1;
    if (dice % 4 == 0) { s.bond.talks = 3; s.bond.last = day * 1440. + minute - 1500 - double(dice % 9) * 1440; s.bond.trust = int8_t(dice % 60); }
    n.state = &s.state; n.bond = &s.bond;
    n.knows = uint8_t(1 + dice % 3);
    if (n.knows > 1) n.tale = ko ? L"\uae30\ucc28 \uc9c0\ubd95\uc5d0 \uc62c\ub77c\ud0d4\ub300\uc694." : L"They say she went up on the roof of a train.";
    if (dice % 6 == 3) { n.deed[0] = L"Lara rode through the market"; n.deed[1] = L"\ub77c\ub77c\uac00 \uc7a5\ud130\ub97c \ub6ab\uace0 \ub2ec\ub838\ub2e4"; n.deed_ago = 200; n.deed_good = true; }
    if (dice % 10 == 7) n.car = small::CarHere;
    if (dice % 13 == 6) n.carsrc = ko ? L"\uc624\ube60" : L"Doris";
    if (dice % 6 == 4) { n.told[0] = L"Lara let off a gun in the street"; n.told[1] = L"\ub77c\ub77c\uac00 \uae38\uc5d0\uc11c \ucd1d\uc744 \uc408\ub2e4"; n.teller = ko ? L"\ud504\ub7ad\ud06c \uc528" : L"Frank"; }
}
}

int main(int argc, char** argv) {
    // The same as small.py finds.
    int mismatches = 0;
    for (const auto& c : kCases) {
        bool plain = false;
        const char* key = small::matched(c.question, c.ko, plain);
        if (std::strcmp(key, c.key) || (*key && plain != c.plain)) { ++mismatches; std::printf("  %s -> %s, small.py says %s\n", utf8(c.question).c_str(), key, c.key); }
    }
    CHECK(!mismatches);
    // Conditions.
    const std::vector<std::string> t = {"tal+", "rain", "h_dog", "worker"};
    CHECK(small::holds("tal+ worker a>17", t, 40, 100, 14, 411) && !small::holds("!rain", t, 40, 100, 14, 411) && !small::holds("a<14", t, 40, 100, 14, 411));
    CHECK(small::holds("dry/rain", t, 40, 100, 14, 411) && !small::holds("dry/snow", t, 40, 100, 14, 411) && small::holds("d>98 h<16", t, 40, 100, 14, 411));
    CHECK(small::holds("04-10..04-12", t, 40, 100, 14, 411) && !small::holds("04-12..04-14", t, 40, 100, 14, 411) && small::holds("04-11", t, 40, 100, 14, 411));
    // Endings.
    std::wstring phrase = L"\ubc30[\uc774\uc5d0\uc694]. \ucc45[\uc774\uc5d0\uc694]. \ubc30[\uc744] \ucc45[\uc744] \uc11c\uc6b8[\uc73c\ub85c] \ud504\ub7ad\ud06c[\uc774\uc5c8\uc5b4\uc694]";
    small::particles(phrase);
    CHECK(phrase == L"\ubc30\uc608\uc694. \ucc45\uc774\uc5d0\uc694. \ubc30\ub97c \ucc45\uc744 \uc11c\uc6b8\ub85c \ud504\ub7ad\ud06c\uc600\uc5b4\uc694");
    CHECK(small::of_you(L"\ub77c\ub77c\uac00 \uc7a5\ud130\ub97c \ub6ab\uace0 \ub2ec\ub838\ub2e4") == L"\uc7a5\ud130\ub97c \ub6ab\uace0 \ub2ec\ub9ac\uc168");
    CHECK(small::of_you(L"\ub77c\ub77c\uac00 \uae38\uc5d0\uc11c \ucd1d\uc744 \uc408\ub2e4") == L"\uae38\uc5d0\uc11c \ucd1d\uc744 \uc3d8\uc168");
    CHECK(small::of_you(L"\ub77c\ub77c\uac00 \ud504\ub7ad\ud06c \ucc28\ub97c \ub4e4\uc774\ubc1b\uc558\ub2e4") == L"\ud504\ub7ad\ud06c \ucc28\ub97c \ub4e4\uc774\ubc1b\uc73c\uc168");
    CHECK(small::of_you(L"\ud504\ub7ad\ud06c\uac00 \ub77c\ub77c\ub97c \uad6c\ud574 \ub0c8\ub2e4").empty() && small::of_you(L"\ub77c\ub77c\uac00 \uc138 \uc0ac\ub78c\uc744 \uc8fd\uc600\ub2e4").empty());
    // A guest asked in her own words: one of his rows, one of the things everybody is asked, or a sentence of his own.
    const std::vector<std::pair<std::wstring, std::wstring>> crossword = {{L"What are you reading?", L"The crossword, miss. Upside down. One has to come at it from all sides."}, {L"Who do you work for?", L"A large family firm. We don't discuss it."}},
        paper = {{L"\ubb58 \uc77d\uace0 \uacc4\uc138\uc694?", L"\uc2ed\uc790\ub9d0\ud480\uc774\uc694. \uac70\uafb8\ub85c \ub4e0 \uac70 \ub9de\uc2b5\ub2c8\ub2e4."}, {L"\uc5b4\ub514\uc11c \uc77c\ud558\uc138\uc694?", L"\ud070 \uac00\uc871 \ud68c\uc0ac\uc785\ub2c8\ub2e4. \ud68c\uc0ac \uc598\uae30\ub294 \uc548 \ud569\ub2c8\ub2e4."}},
        hooks = {{L"\uadf8 \ucd1d, \ud5c8\uac00\ub294 \ubc1b\uc73c\uc168\uc5b4\uc694?", L"\uc544\uc8fc \uc88b\uc740 \uc774\ub984\uc744 \ubc1b\uc558\uc9c0. \ud5c8\uac00\uae4c\uc9c0 \ubc1b\uc544\uc57c \ud558\ub294 \uc904\uc740 \ubab0\ub790\uc18c."}};
    CHECK(small::guest_row(L"are you reading a newspaper", crossword, false) == 0 && small::guest_row(L"Is that a crossword?", crossword, false) == 0 && small::guest_row(L"what kind of work do you do", crossword, false) == 1);
    CHECK(small::guest_row(L"\ubb34\uc2a8 \uc2e0\ubb38 \uc77d\uc5b4\uc694?", paper, true) == 0 && small::guest_row(L"\uc2ed\uc790\ub9d0\ud480\uc774 \uc88b\uc544\ud558\uc138\uc694?", paper, true) == -1 && small::guest_row(L"\ud68c\uc0ac \uc774\ub984\uc774 \ubb50\uc608\uc694?", paper, true) == -1 && small::guest_row(L"\uc5b4\ub5a4 \ud68c\uc0ac\uc608\uc694?", paper, true) == 1);
    CHECK(small::guest_row(L"\uc774\ub984\uc774 \ubb50\uc608\uc694?", hooks, true) == -1 && small::guest_row(L"\ucd1d \ud5c8\uac00\uc99d \uc788\uc5b4\uc694?", hooks, true) == 0 && small::guest_row(L"", hooks, true) == -1 && small::guest_row(L"\ubc14\ub2e4\ub294 \uc65c \ud30c\ub798\uc694?", hooks, true) == -1);
    CHECK(small::guest_answer("blackcoat", L"What's your name?", false).find(L"Smith") != std::wstring::npos && small::guest_answer("nobody", L"Hello", false).empty() && !small::guest_talks("nobody"));
    CHECK(small::guest_answer("colonel", L"\uace0\ub9c8\uc6cc\uc694", true) == L"\ubcc4\ub9d0\uc744 \ub2e4 \ud558\uc2dc\uc624." && small::guest_answer("desmond", L"\uc800 \uc544\uc138\uc694?", true).find(L"\ud638\ucd9c") != std::wstring::npos);
    const auto one = small::guest_answer("drifter", L"\ubc14\ub2e4\ub294 \uc65c \ud30c\ub798\uc694?", true), two = small::guest_answer("drifter", L"\ubc14\ub2e4\ub294 \uc65c \ud30c\ub798\uc694?", true), three = small::guest_answer("drifter", L"\ubc14\ub2e4\ub294 \uc65c \ud30c\ub798\uc694?", true);
    CHECK(!one.empty() && one != two && two != three && one != three);
    if (argc < 3) { std::printf("%s: %d failed (no city given)\n", bad ? "FAIL" : "ALL PASS", bad); return bad != 0; }

    citizens::Citizens book;
    CHECK(book.load(std::wstring(argv[2], argv[2] + std::strlen(argv[2])).c_str()));
    city::File townFile;
    std::string why;
    CHECK(townFile.load(std::wstring(argv[1], argv[1] + std::strlen(argv[1])).c_str(), why));
    traffic::Net net;
    CHECK(net.bind(townFile, why));
    Scene c;
    for (uint32_t i = 0; i < net.places.n; ++i) c.places.push_back({net.places[i].x, net.places[i].z, net.places[i].kind});
    std::mt19937 dice(argc > 5 ? 11u : 5u);
    const auto draw = [&](unsigned n) { return unsigned(dice() % n); };
    const auto anybody = [&] { uint32_t w; do w = draw(unsigned(book.citizens())); while (book.age(w) < 3); return w; };

    if (argc > 5) {                                         // talks to read
        const bool ko = !std::strcmp(argv[3], "ko");
        FILE* f = std::fopen(argv[5], "wb");
        if (!f) return 1;
        const wchar_t* const own[2][7] = {{L"How are you keeping?", L"What do you do?", L"Any news round here?", L"Where were you born?", L"What's your name?", L"Have you any family?", L"Do you know me?"},
            {L"\uc694\uc998 \uc5b4\ub5bb\uac8c \uc9c0\ub0b4\uc138\uc694?", L"\ubb34\uc2a8 \uc77c \ud558\uc138\uc694?", L"\uc694\uc998 \ubb34\uc2a8 \uc18c\ubb38 \uc5c6\uc5b4\uc694?", L"\uc5ec\uae30\uac00 \uace0\ud5a5\uc774\uc138\uc694?", L"\uc131\ud568\uc774 \uc5b4\ub5bb\uac8c \ub418\uc138\uc694?", L"\uac00\uc871\uc740 \uc5b4\ub5bb\uac8c \ub418\uc138\uc694?", L"\uc800 \uc544\uc138\uc694?"}};
        std::vector<std::set<std::wstring>> before;
        int answers = 0, again = 0;
        for (int i = 0; i < atoi(argv[4]); ++i) {
            const uint32_t who = anybody();
            const int day = int(draw(200)), minute = 7 * 60 + int(draw(15 * 60));
            const unsigned kind = dice();
            std::set<std::wstring> mine;
            int deep = 0;
            set(c, book, who, day, minute, ko, kind);
            std::fprintf(f, "#%d %s (%d) %s | day %d %02d:%02d%s\n", i + 1, utf8(book.name(who, ko)).c_str(), book.age(who), book.ways(who), day, minute / 60, minute % 60, c.now.rain ? " rain" : "");
            std::wstring q = ko ? L"\uc548\ub155\ud558\uc138\uc694" : L"Hello";
            for (int k = 0; k < 7; ++k) {
                std::wstring a = small::answer(book, c.now, q.c_str(), deep);
                const bool out = !a.empty();
                if (!out) { citizens::Now n; n.days = day; n.minute = minute; n.rain = c.now.rain; a = book.answer(who, q.c_str(), n, ko, deep, c.places.data(), c.now.here, c.now.doing, c.now.there); }
                std::fprintf(f, "  > %s\n    %s%s\n", utf8(q).c_str(), utf8(a).c_str(), out ? "" : "   [dat]");
                ++answers;
                for (const auto& b : before) if (b.count(a)) { ++again; break; }
                mine.insert(a);
                if (k == 5) { q = ko ? L"\uc548\ub155\ud788 \uacc4\uc138\uc694" : L"Goodbye"; continue; }
                const auto r = small::rows(book, c.now);
                q = small::waits(who) || (draw(100) < 62 && !r.empty()) ? r[draw(unsigned(r.size()))] : own[ko][draw(7)];
            }
            std::fprintf(f, "\n");
            before.push_back(std::move(mine));
            if (before.size() > 10) before.erase(before.begin());
        }
        std::fclose(f);
        std::printf("%d answers, %d of them (%.1f %%) had been given in one of the ten talks before\n", answers, again, 100. * again / answers);
        return 0;
    }
    // Everybody has something to say to everything, and nothing of the tables' own signs is left in it.
    int none = 0, long_ = 0, lines = 0;
    std::set<std::string> silent;
    for (int i = 0; i < 260; ++i) {
        const uint32_t who = anybody();
        const bool ko = i & 1;
        set(c, book, who, int(draw(300)), 7 * 60 + int(draw(15 * 60)), ko, dice());
        for (int k = 0; k < small::topics(); ++k) {
            const auto a = small::line(book, c.now, small::topic_key(k));
            if (a.empty()) { ++none; silent.insert(small::topic_key(k)); continue; }
            ++lines;
            long_ += a.size() > (ko ? 120u : 260u);
            if (a.find_first_of(L"{}[]") != std::wstring::npos) { ++bad; std::printf("FAILED %s: %s\n", small::topic_key(k), utf8(a).c_str()); }
        }
    }
    CHECK(!long_);
    CHECK(lines > 20000);
    std::printf("%d lines, %d times nothing:", lines, none);
    for (const auto& topic : silent) std::printf(" %s", topic.c_str());
    std::printf("\n");
    // A question back, its answer, and the memory of it.
    int asked = 0, kept = 0;
    for (int i = 0; i < 900 && (!asked || !kept); ++i) {
        const uint32_t who = anybody();
        small::forget();
        int deep = 0;
        set(c, book, who, 40, 14 * 60, true, 1 + 4 * unsigned(i));
        c.now.deed[1].clear(); c.now.told[1].clear();
        for (const wchar_t* q : {L"\uc548\ub155\ud558\uc138\uc694", L"\uc74c\uc545 \uc88b\uc544\ud558\uc138\uc694?", L"\ub3d9\ubb3c \ud0a4\uc6b0\uc138\uc694?", L"\uc5ec\uae30 \uc0b4\uae30 \uc5b4\ub54c\uc694?"}) if (!small::waits(who)) small::answer(book, c.now, q, deep);
        if (!small::waits(who)) continue;
        ++asked;
        const auto r = small::rows(book, c.now);
        CHECK(r.size() == 3);
        CHECK(!small::answer(book, c.now, r[0].c_str(), deep).empty() && !small::waits(who));
        const auto later = small::rows(book, c.now);
        CHECK(later != r);
        std::vector<uint8_t> file(37, uint8_t(7)), again;   // kept behind the minds' bytes, and read off their end
        small::save(file);
        CHECK(file.size() > 37 + 8);
        small::forget();
        CHECK(small::load(file.data(), file.size()) == 37);
        again.assign(37, uint8_t(7));
        small::save(again);
        CHECK(again == file && small::load(file.data(), 37) == 37 && small::load(file.data(), 0) == 0);
        small::load(file.data(), file.size());
        set(c, book, who, 43, 14 * 60, true, 1);
        c.now.deed[1].clear(); c.now.told[1].clear();
        c.now.bond = nullptr;
        small::rows(book, [&] { auto n = c.now; n.citizen = who ? who - 1 : who + 1; return n; }());         // she speaks to somebody else in between
        const auto hello = small::answer(book, c.now, L"\uc548\ub155\ud558\uc138\uc694", deep);
        kept += !hello.empty();
    }
    CHECK(asked && kept);
    // Somebody is in town on an occasion: told of on asking, with the street he stands in, and not again at once.
    thought::On on[2] = {{"cider", 0}, {"bank", 0}};
    for (uint32_t i = 0; i < net.places.n && !on[1].place; ++i) if (net.places[i].kind == traffic::Monument) on[1].place = on[0].place = i;
    int told = 0, offered = 0;
    for (int i = 0; i < 40; ++i) {
        const uint32_t who = anybody();
        small::forget();
        int deep = 0;
        set(c, book, who, 40, 14 * 60, true, 1);
        c.now.on = on; c.now.on_n = 2;
        const auto a = small::answer(book, c.now, L"\ub3c4\uc640\ub4dc\ub9b4\uae4c\uc694?", deep);
        offered += a.find(L"\uc0ac\uacfc\uc8fc") != std::wstring::npos;
        const auto b = small::answer(book, c.now, L"\uc5ec\uae30\ub294 \ubb50\uac00 \ubcfc\ub9cc\ud574\uc694?", deep);
        told += b.find(L"\uc740\ud589") != std::wstring::npos;
        CHECK(b.find(L"\uc0ac\uacfc\uc8fc") == std::wstring::npos || a.find(L"\uc0ac\uacfc\uc8fc") == std::wstring::npos);
    }
    CHECK(offered == 40 && told > 8 && told < 38);
    // They are not greeted who ask what somebody is like; the same question a second time is known again; and Lara is asked after by her name.
    for (int i = 0; i < 12; ++i) {
        uint32_t who = 0;
        do who = anybody(); while (book.age(who) < 20 || book.age(who) > 60);
        small::forget();
        int deep = 0;
        set(c, book, who, 40, 14 * 60, false, 6);
        c.now.deed[0].clear(); c.now.deed[1].clear(); c.now.told[0].clear(); c.now.told[1].clear(); c.now.tale.clear();
        c.now.knows = 1;
        const auto like = small::answer(book, c.now, L"What are they like, the people you work with?", deep);
        CHECK(!like.empty() && like.find(L"Hello") == std::wstring::npos);
        const bool first = small::answer(book, c.now, L"What do you do?", deep).empty();
        CHECK(first && !small::answer(book, c.now, L"What do you do?", deep).empty());
        CHECK(!small::answer(book, c.now, L"Have you heard of Lara Croft?", deep).empty());
        c.now.knows = 3;
        CHECK(!small::answer(book, c.now, L"Do you know Lara Croft?", deep).empty());
    }
    // A place however it is spaced; and a short name is not found across two words.
    {
        const int library = book.nearest(L"\uc2dc\ub9bd \ub3c4\uc11c\uad00 \uc5b4\ub514\uc608\uc694?", c.places.data(), 0);
        CHECK(library >= 0 && library == book.nearest(L"\uc2dc\ub9bd\ub3c4\uc11c\uad00 \uc5b4\ub514\uc608\uc694?", c.places.data(), 0));
        CHECK(book.nearest(L"\uc2dc\uc7a5 \uc5b4\ub514\uc608\uc694?", c.places.data(), 0) >= 0 && book.nearest(L"\ub2e4\uc2dc \uc7a5\ub09c\uce58\uba74 \uc548 \ub3fc\uc694", c.places.data(), 0) < 0);
    }
    // A touch in passing: about as often as it should be, in both languages, a child as a child, and no line twice within ten minutes.
    for (const bool ko : {false, true}) for (const char* key : {"touch_by", "touch_behind", "touch_into", "touch_thick", "touch_shuffle", "touch_dropped"}) {
        small::forget();
        std::map<std::wstring, double> when;
        int words = 0, small_ones = 0;
        for (int i = 0; i < 900; ++i) {
            const uint32_t who = anybody();
            set(c, book, who, 40, 14 * 60, ko, unsigned(i));
            const double at = i * 40.;                      // seconds
            const auto s = small::touch(book, c.now, key, 1 + i % 8, at);
            if (s.empty()) continue;
            ++words;
            small_ones += book.age(who) < 14;
            CHECK(s.size() <= (ko ? 40u : 60u) && s.find_first_of(L"{}[]") == std::wstring::npos);
            const auto it = when.find(s);
            CHECK(it == when.end() || at - it->second >= 600);
            when[s] = at;
        }
        const bool always = !std::strcmp(key, "touch_into") || !std::strcmp(key, "touch_dropped"), half = !std::strcmp(key, "touch_behind");
        CHECK(words > (always ? 500 : half ? 330 : 200) && words < (always ? 901 : half ? 520 : 380) && small_ones && when.size() > 9);
    }
    CHECK(small::touch(book, c.now, "touch_nothing", 1, 0).empty());
    {   // a minute in the throng, three contacts a second: a few words, not a chorus
        small::forget();
        int words = 0;
        for (int i = 0; i < 180; ++i) { set(c, book, anybody(), 40, 14 * 60, true, unsigned(i)); words += !small::touch(book, c.now, "touch_thick", 1, i / 3.).empty(); }
        CHECK(words >= 2 && words <= 4);
    }
    // Her open car: who says what of it, once a day each, nothing of the tables' signs, and he knows it again; the older ones only if they were here then.
    {
        std::map<std::string, std::set<std::wstring>> had;
        std::map<std::string, int> role;
        int again = 0, twice = 0, runs = 0;
        std::wstring before;
        small::forget();
        for (uint32_t who = 0; who < uint32_t(book.citizens()); ++who) {
            float eager = 0;
            const bool ko = who % 2 != 0, stands = who % 3 != 0;
            const std::string key = small::car_role(book, who, stands, !stands, eager);
            if (key.empty()) { CHECK(eager == 0 && book.age(who) < 5); continue; }
            ++role[key];
            if (role[key] > 260) continue;
            set(c, book, who, 40, 14 * 60, ko, who * 7 + 1);
            c.now.car = small::CarHere | small::CarStop * (who % 5 == 1) | small::CarMarket * (who % 5 == 2);
            small::car_seen(who, 40 * 1440. + 839);
            const auto s = small::car(book, c.now, key.c_str());
            CHECK(!s.empty() && s.size() <= (ko ? 56u : 130u) && s.find_first_of(L"{}[]") == std::wstring::npos);
            twice += s == before; ++runs;
            before = s;
            had[key].insert(s);
            CHECK(small::car(book, c.now, key.c_str()).empty());
            const bool then = s.find(L"1961") != std::wstring::npos || s.find(L"overtook") != std::wstring::npos || s.find(L"\ucd94\uc6d4") != std::wstring::npos;
            if (then) { const auto past = book.say(who, citizens::Past, false); const auto at = past.find(L"came here in "); CHECK(book.age(who) > 43 && (at == std::wstring::npos || _wtoi(past.c_str() + at + 13) < 1955)); }
            CHECK(small::car_bits(who, 40 * 1440. + 841) == 0 && small::car_bits(who, 41 * 1440. + 900) == 3);
            c.now.day = 42;
            small::car_seen(who, 42 * 1440. + 840);
            again += !small::car(book, c.now, key.c_str()).empty();
            CHECK(!small::car(book, c.now, "car_horn").empty() && !small::car(book, c.now, "car_horn").empty());
        }
        for (const char* key : {"car_pass", "car_boys", "car_year", "car_kerb", "car_law", "car_rival", "car_ear"}) {
            std::printf("  %s: %d people, %zu different lines\n", key, role[key], had[key].size());
            CHECK(role[key] > 8 && had[key].size() > 8);
        }
        CHECK(again == runs && twice * 40 < runs && small::car_talk(42 * 1440. + 1000) == 7 && small::car_talk(42 * 1440. + 850) == 0);
        std::vector<uint8_t> file(9, uint8_t(3)), more(9, uint8_t(3));
        small::save(file);
        small::forget();
        CHECK(small::load(file.data(), file.size()) == 9 && small::car_talk(42 * 1440. + 1000) == 7);
        small::save(more);
        CHECK(more == file);
        small::forget();
        for (uint32_t i = 0; i < 5000; ++i) small::car_seen(i, 60000. + i);
        CHECK(small::car_known(4999, 0) && !small::car_known(10, 0));
    }
    // The fifth time in a day he only nods; how he says a thing goes with it.
    for (int i = 0; i < 40; ++i) {
        const uint32_t who = anybody(), other = (who + 1) % uint32_t(book.citizens());
        small::forget();
        std::set<std::wstring> all;
        for (int k = 0; k < 6; ++k) {
            int deep = 0;
            set(c, book, who, 40, 9 * 60 + 60 * k, i % 2 != 0, 1);
            c.now.deed[0].clear(); c.now.deed[1].clear(); c.now.told[0].clear(); c.now.told[1].clear();
            c.now.bond = nullptr;
            const auto hello = small::answer(book, c.now, i % 2 ? L"\uc548\ub155\ud558\uc138\uc694" : L"Hello", deep);
            CHECK(!hello.empty() && (hello[0] == L'(') == (k > 3));
            if (!all.insert(hello).second && k <= 3) { ++bad; std::printf("FAILED said twice in a day: %s (%d, %s)\n", utf8(hello).c_str(), book.age(who), book.ways(who)); }
            if (k == 1) CHECK(hello != L"I've stopped being surprised." && hello != L"Are you sure you're not lost?" && hello != L"What now?");      // of the third time
            const auto& how = small::shown();
            CHECK(how.serial && how.citizen == who && how.act < city::kActs && how.then < city::kActs && how.manner < city::kManners && how.mien < city::kMiens);
            if (k > 3) CHECK(how.act == city::ActNod || how.act == city::ActWave);
            small::answer(book, c.now, i % 2 ? L"\uc548\ub155\ud788 \uacc4\uc138\uc694" : L"Goodbye", deep);
            CHECK(small::shown().then == city::ActWave);
            auto n = c.now;
            n.citizen = other;
            small::rows(book, n);                           // somebody else in between
        }
    }
    // Two of them, overheard: neighbours, friends and kin; nothing of the tables' own signs, and not the same exchange all the time.
    small::forget();
    std::map<std::wstring, int> firsts;
    int pairs = 0, silent_ = 0, of_car = 0;
    FILE* out = argc > 3 ? std::fopen(argv[3], "wb") : nullptr;
    for (int i = 0; pairs < 1500 && i < 20000; ++i) {
        const uint32_t who = anybody();
        int factCount = 0;
        const uint64_t* f = book.facts(who, factCount);
        if (!factCount) continue;
        const uint32_t other = citizens::fact(f[draw(unsigned(factCount))]).to;
        if (other >= uint32_t(book.citizens()) || other == who || book.age(who) < 16 || book.age(other) < 16) continue;
        const bool ko = i % 4 != 0;
        const int day = int(draw(300)), minute = 8 * 60 + int(draw(13 * 60));
        const unsigned kind = dice();
        set(c, book, other, day, minute, ko, kind);
        Scene d;
        d.places = c.places;
        set(d, book, who, day, minute, ko, kind);
        d.now.on = on; d.now.on_n = 2;
        if (i % 3 == 0 && day > 4) {                        // he saw her car two days ago, and what others said to her has gone round
            auto n = d.now;
            n.day -= 2;
            static const char* const kAloud[3] = {"car_ear", "car_law", "car_rival"};
            small::car(book, n, kAloud[i / 3 % 3]);
            small::car_seen(who, n.day * 1440. + n.minute);
            d.now.carsrc.clear();
        }
        const auto r = small::pair(book, d.now, c.now);
        ++pairs;
        if (r.empty()) { ++silent_; continue; }
        CHECK(r.size() >= 2 && r.size() <= 5);
        for (const auto& l : r) {
            if (l.second.size() >= 192) std::printf("too long: %s\n", utf8(l.second).c_str());
            CHECK((l.first == who || l.first == other) && !l.second.empty() && l.second.size() < 192 && l.second.find_first_of(L"{}[]") == std::wstring::npos);
            if (out && pairs < 160) std::fprintf(out, "%s%s: %s\n", &l == &r[0] ? "\n" : "", utf8(book.name(l.first, ko)).c_str(), utf8(l.second).c_str());
        }
        ++firsts[r[0].second];
        of_car += r[0].second.find(L"car") != std::wstring::npos || r[0].second.find(L" \ucc28") != std::wstring::npos;
    }
    if (out) std::fclose(out);
    int most = 0;
    for (const auto& q : firsts) most = (std::max)(most, q.second);
    std::printf("%d pairs, %d of them silent, %zu beginnings, the commonest %d times\n", pairs, silent_, firsts.size(), most);
    CHECK(of_car > 20 && of_car < 300);
    CHECK(pairs == 1500 && silent_ < 60 && firsts.size() > 90 && most < 90);
    std::printf("%s: %d failed\n", bad ? "FAIL" : "ALL PASS", bad);
    return bad != 0;
}

#include "stubs_fight.h"
