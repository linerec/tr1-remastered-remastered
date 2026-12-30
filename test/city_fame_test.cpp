// Lara's fame: from the game's book to chapters, who knows what, nothing of what is not finished, and how the news of it goes.
//   city_fame_test                       the checks that need no files
//   city_fame_test CITIZENS.DAT [OUT]    with the town: the shares, a rehearsal of the steps side by side into OUT (UTF-8)
#define NOMINMAX
#include <windows.h>

#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "../src/city_citizens.h"
#include "../src/city_fame.h"
#include "../src/trek.h"
#include "../src/year.h"

namespace trmod {
uint8_t* g_base = nullptr;
void log(const char*, ...) {}
bool cfg_testing() { return true; }
int cfg_int(const wchar_t*, const wchar_t*, int d) { return d; }
void cfg_set_int(const wchar_t*, const wchar_t*, int) {}
namespace year {
static Kept g_kept;
Kept& kept() { return g_kept; }
void keep() {}
static int g_today = 100;
int today() { return g_today; }
}
}
using namespace trmod;
namespace {
int bad = 0, good = 0;
void check(bool ok, const char* what) { ok ? ++good : ++bad; if (!ok) printf("FAILED %s\n", what); }
std::string utf8(const std::wstring& s) {
    const int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0, nullptr, nullptr);
    std::string o(size_t(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.data(), int(s.size()), &o[0], n, nullptr, nullptr);
    return o;
}
uint32_t run(int a, int b) { uint32_t m = 0; for (int i = a; i <= b; ++i) m |= 1u << (i - 1); return m; }
uint32_t of(uint32_t one, uint32_t two, uint32_t three, uint32_t whole3 = 0) { const uint32_t b[3] = {one, two, three}, w[3] = {0, 0, whole3}; return fame::from_bits(b, w); }
using namespace fame;
// Saved games in the order they were made: {game, level}.
struct Saves { Slot s[3 * kSlots]; };
Saves saves(std::initializer_list<std::pair<int, int>> l) { Saves r; int n[3] = {}, k = 0; for (const auto& q : l) r.s[(q.first - 1) * kSlots + n[q.first - 1]++] = {uint32_t(++k), uint8_t(q.second)}; return r; }
uint32_t third(std::initializer_list<int> levels, uint32_t done, uint32_t* begun = nullptr) {
    Saves r;
    int k = 0;
    for (int q : levels) { r.s[2 * kSlots + k] = {uint32_t(k + 1), uint8_t(q)}; ++k; }
    const uint32_t b[3] = {0, 0, done}, w[3] = {};
    return from_bits(b, w, begun, r.s);
}
constexpr uint32_t kTwo = 1u << GreatWall | 1u << Venice | 1u << Rig | 1u << Tibet | 1u << Xian, kThree = 1u << India | 1u << Pacific | 1u << London | 1u << Nevada | 1u << Antarctica,
                   kOne = 1u << Peru | 1u << Greece | 1u << Egypt | 1u << Atlantis;
constexpr uint32_t kReal = bit(Peru) | kTwo | bit(India) | bit(London);       // of a real game: see 0x2E1019 below
Saves real() { return saves({{1, 18}, {1, 18}, {1, 16}, {2, 3}, {2, 4}, {2, 11}, {2, 12}, {2, 14}, {2, 15}, {2, 16}, {2, 17}, {2, 18}, {2, 19}, {2, 4},
                            {3, 21}, {3, 1}, {3, 2}, {3, 3}, {3, 4}, {3, 9}, {3, 9}, {3, 11}, {3, 12}, {3, 12}, {3, 5}, {3, 6}}); }
const struct { const char* name; uint32_t bits; int step; } kSteps[] = {
    {"nothing finished", 0, 0}, {"Peru", bit(Peru), 1}, {"I", kOne, 2}, {"Peru, and II up to Xian", bit(Peru) | kTwo, 3}, {"as a real game stood: Peru, II up to Xian, India, London; now in the islands", kReal, 4},
    {"I and II", kOne | kTwo | bit(HomeAgain), 4}, {"I, II and III", kOne | kTwo | bit(HomeAgain) | kThree, 5}};
const char* const kSorts[] = {"anybody", "pupil", "scholar", "docker", "clergy", "police", "dealer", "press", "shop", "old", "young", "traveller", "envious"};
const char* const kMeet[] = {"-", "glance", "nudge", "asks for her name", "photograph", "child stares", "know-all", "disapproves", "reporter"};
}

int main(int argc, char** argv) {
    // ---- the game's book
    check(of(0, 0, 0) == 0 && of(run(1, 3), 0, 0) == 0 && of(run(1, 4), 0, 0) == bit(Peru), "Peru is four levels");
    check(of(run(1, 4), run(1, 17), 0) == (bit(Peru) | kTwo), "Peru, and the second game without going home");
    check(of(run(1, 15), run(1, 18), run(1, 19)) == (kOne | kTwo | bit(HomeAgain) | kThree), "all three");
    check(of(0, 0, run(1, 12)) == bit(India) && of(0, 0, run(1, 16)) == (kThree & ~bit(Antarctica)), "without the saved games the three in the middle are sure only once she is on the ice");
    uint32_t some = 0;
    check(third({1, 2, 3, 4, 9, 9, 11, 12, 12, 5, 6}, run(1, 12), &some) == (bit(India) | bit(London)) && some == bit(Pacific), "London done, in the islands now");
    check(third({1, 4, 9, 11}, run(1, 8), &some) == bit(India) && some == (bit(Pacific) | bit(London)), "London entered first: the islands are not done for that");
    check(third({4, 5, 7, 9, 10}, run(1, 8)) == (bit(India) | bit(Pacific)), "the islands without a save in their last level, London begun after them");
    check(third({4, 5, 9, 7, 10}, run(1, 8)) == bit(India), "now here, now there: not sure");
    check(third({4, 5, 6, 21}, run(1, 8)) == bit(India), "the add-on is a game of its own and says nothing");
    check(third({4, 13, 15, 8, 12, 16}, run(1, 15)) == (kThree & ~bit(Antarctica)), "a save on the ice");
    check(of(run(4, 4), 0, 0) == bit(Peru) && of(run(1, 3) | run(5, 8), 0, 0) == 0, "the last level closes a chapter, whatever was left out");
    check(of(0, 0, 0, 1) == kThree, "the mark of a finished game");
    check(of(run(1, 15) | run(16, 17), 0, 0) == (kOne | bit(Cat)) && of(run(1, 19), 0, 0) == (kOne | bit(Cat) | bit(Hive)), "the add-on of I");
    check(of(run(16, 19), 0, 0) == bit(Cat), "nobody hears of the island's second end before its first");
    {
        const uint32_t b[3] = {0x2E1019, 0x1FFFF, 0xFFF}, w[3] = {}, now = bit(Greece) | bit(Atlantis) | bit(Cat) | bit(HomeAgain) | bit(Mask) | bit(Pacific) | bit(Artifact);
        some = 0;
        check(from_bits(b, w, &some, real().s) == kReal && some == now, "a real game: levels here and there, cut scenes among them");
        check(from_bits(b, w, &some) == (kReal & ~bit(London)), "the same when the saved games cannot be read");
        fame::rehearse_book(b[0], b[1], b[2], real().s);
        check(step() == 4 && finished() == (kReal | bit(Before)) && under_way() == now, "the same, in the town");
        check(spoils(L"Puna is the name.") && spoils(L"She found Tihocan.") && spoils(L"Atlantis, they say.") && !spoils(L"She is in Greece."), "said to be there, and nothing more");
        fame::rehearse_book(0, 0x7, 0);
        check(finished() == (bit(GreatWall) | bit(Before)) && under_way() == bit(Venice) && !spoils(L"Venice, the travel agent says.") && spoils(L"Bartoli lives there."), "in the middle of Venice");
        fame::rehearse(0, ByProgress);
        check(!under_way() && spoils(L"Venice, the travel agent says."), "and not before she goes");
    }
    check(of(0, run(19, 22), run(21, 26)) == (bit(Mask) | bit(Artifact)) && of(0xFFFFFFFFu, 0, 0) == 0, "the other add-ons, and rubbish");

    citizens::Citizens people;
    const bool town = argc > 1 && people.load(std::wstring(argv[1], argv[1] + strlen(argv[1])).c_str());
    if (argc > 1) check(town, "citizens.dat");
    fame::open(town ? &people : nullptr);
    fame::rehearse(0, ByProgress);
    check(step() == 0 && finished(Before) && finished() == bit(Before) && std::string(chapter_name(Before)) == "before", "before the first game");
    for (const auto& s : kSteps) { fame::rehearse(s.bits, ByProgress); if (step() != s.step) printf("%s: %d\n", s.name, step()); check(step() == s.step, "the steps"); }
    fame::rehearse(bit(Antarctica), ByProgress); check(step() == 4, "one chapter does not make her a household word");
    fame::rehearse(0, World); check(step() == 5 && finished() == bit(Before), "world famous, and nothing told");
    fame::rehearse(kOne, Nobody); check(step() == 0 && finished() == 0 && meetings() == 0, "unknown");
    // ---- no word too early
    {
        trek::Life life;
        auto& trip = life.trips[regions::find("venice")];
        fame::rehearse(bit(Venice), ByProgress);
        check(finished(Venice), "native chapter without a trip");
        trip.state = trek::Away;
        trek::publish(life);
        check(!finished(Venice) && !(done() & bit(Venice)), "a waiting trip overrides the native chapter");
        check(!trek::brought(Venice), "she is still away");
        fame::rehearse(0, ByProgress);
        trip.state = trek::Home;
        trip.brought = 1;
        trek::publish(life);
        check(finished(Venice) && (done() & bit(Venice)), "a returned trip is news");
        check(trek::brought(Venice) && !trek::brought(GreatWall), "and a step of the story");
        trek::publish({});
        check(!finished(Venice), "no news of another life");
        // Done in the games by themselves: fame, and the story is still to be lived.
        fame::rehearse(bit(Venice) | bit(GreatWall), ByProgress);
        check((done() & bit(Venice)) && !trek::brought(Venice) && !trek::brought(GreatWall), "the games' own book is no step of a story");
        const int w = trek::done_flag("wall_done"), v = trek::done_flag("venice_done");
        check(w >= 0 && v >= 0 && regions::k_regions[w].chapter == GreatWall && regions::k_regions[v].chapter == Venice, "the flags of the regions");
        check(trek::done_flag("slow_done") < 0 && trek::done_flag("_done") < 0 && trek::done_flag("venice") < 0 && trek::done_flag("a_name_too_long_for_any_region_done") < 0, "no others");
    }
    fame::rehearse(bit(Peru), ByProgress);
    check(spoils(L"She was in Venice, wasn't she?") && spoils(L"\ub9cc\ub9ac\uc7a5\uc131\uc5d0 \uac14\ub2e4\uba74\uc11c\uc694") && !spoils(L"Qualopec, in Peru.") && !spoils(L"She went out on a boat to see a temple."), "names that give a chapter away");
    for (uint32_t set : {0u, bit(Peru), kOne, bit(Peru) | kTwo, bit(India) | bit(Nevada)}) {
        fame::rehearse(set, ByProgress);
        int wrong = 0;
        for (int c = 0; c < Chapters; ++c) for (int p = 0; p < Pages; ++p) for (int k = 0; k < 9; ++k) for (int ko = 0; ko < 2; ++ko) {
            const auto t = print(c, Page(p), k, ko != 0);
            if (!t.empty() && (!finished(Chapter(c)) || spoils(t.c_str()))) ++wrong;
        }
        check(!wrong, "print keeps the law");
    }
    if (!town) { printf("%d good, %d bad\nRESULT: %s (no town given)\n", good, bad, bad ? "FAIL" : "ALL PASS"); return bad != 0; }

    // ---- the town
    const int n = people.citizens();
    const double noon = 100 * 1440 + 720;
    FILE* out = nullptr;
    if (argc > 2) fopen_s(&out, argv[2], "wb");
    std::vector<uint32_t> cast;                             // the same thirteen in every step
    fame::rehearse(kOne | kTwo | bit(HomeAgain) | kThree, ByProgress);
    for (int s = 0; s < Sorts; ++s) {
        int left = 3;
        for (int c = 200 * s; c < n; ++c) { const auto k = knows(uint32_t(c), noon); if (k.sort == s && k.face && (s == Pupil || people.age(uint32_t(c)) > 17) && !--left) { cast.push_back(uint32_t(c)); break; } }
    }
    for (const auto& s : kSteps) {
        if (s.bits == kReal) fame::rehearse_book(0x2E1019, 0x1FFFF, 0xFFF, real().s); else fame::rehearse(s.bits, ByProgress);
        int grown = 0, face = 0, name = 0, spoiled = 0, by_sort[Sorts][3] = {}, best[Chapters + 1] = {}, wrong = 0;
        for (int c = 0; c < n; ++c) {
            const auto k = knows(uint32_t(c), noon);
            const bool kid = k.sort == Pupil;
            if (!kid) { ++grown; face += k.face; name += k.name; }
            ++by_sort[k.sort][0]; by_sort[k.sort][1] += k.name; by_sort[k.sort][2] += k.face;
            if (k.name) ++best[k.best < Chapters ? k.best : Chapters];
            if (k.chapters & ~finished()) ++wrong;
            if (c % 7 == 0) for (int a = 0; a < Asks; ++a) for (int ko = 0; ko < 2; ++ko) if (spoils(line(uint32_t(c), noon, Ask(a), ko != 0).c_str())) ++spoiled;
            if (c % 5 == 0) for (int ko = 0; ko < 2; ++ko) { const auto f = facts(uint32_t(c), noon, ko != 0); if (spoils(f.c_str())) ++spoiled; if (f.size() > 400) ++wrong; }
        }
        const float f = float(face) / float(grown), m = float(name) / float(grown);
        check(std::fabs(f - share()) < .02f && std::fabs(m - named()) < .02f, "the shares of the grown-ups");
        check(!spoiled && !wrong, "nobody knows what has not happened");
        if (f < share() - .02f || f > share() + .02f) printf("%s: face %.3f name %.3f\n", s.name, f, m);
        // Two hours on foot in a busy street: every two seconds somebody else comes close.
        int met_[Meetings] = {}, glances = 0, mute = 0;
        std::set<uint32_t> once;
        static double clock = 1000;
        clock += 1000;
        fame::Her her; her.speed = 1.5f;
        for (int i = 0; i < 3600; ++i, clock += 2) {
            const uint32_t c = uint32_t((uint64_t(i) * 7919 + 13) % uint64_t(n));
            const double minute = noon + i * 2 / 180. * 60;
            const auto w = meeting(c, minute, clock, her, {3.f, .0f, 0.f, 0.f, 4});
            if (w > Glance) { const auto e = words(c, minute, w, false), o = words(c, minute, w, true); if (e.empty() || o.empty() || spoils(e.c_str()) || spoils(o.c_str())) { ++mute; printf("no word: %u %s\n", c, kMeet[w]); } }
            if (w != NoMeeting) { met(c, minute, w); ++met_[w]; if (w != Glance) once.insert(c); else ++glances; }
        }
        int all = 0;
        for (int k = Nudge; k < Meetings; ++k) all += met_[k];
        printf("%-26.26s step %d  face %4.1f%%  name %4.1f%%  in two hours %2d met (%.1f expected), %d glances\n", s.name, step(), 100 * f, 100 * m, all, 8 * meetings(), glances);
        check(!mute, "whoever comes up to her says something, and nothing that would give anything away");
        check(all <= 8 * meetings() * 2 + 2 && all >= int(8 * meetings() * .45f), "the measure of meetings");
        if (!out) continue;
        fprintf(out, "# Step %d: %s\n\nHer face: %.0f in 100 grown-ups. Her name: %.0f in 100. In two hours on foot: %d encounters", step(), s.name, 100 * f, 100 * m, all);
        for (int k = Nudge; k < Meetings; ++k) if (met_[k]) fprintf(out, ", %s %d", kMeet[k], met_[k]);
        fprintf(out, "; %d who only looked twice.\n\nBy sort (name / face in 100):", glances);
        for (int k = 0; k < Sorts; ++k) if (by_sort[k][0]) fprintf(out, " %s %d/%d,", kSorts[k], 100 * by_sort[k][1] / by_sort[k][0], 100 * by_sort[k][2] / by_sort[k][0]);
        fprintf(out, "\nWhat comes up first:");
        for (int c = 0; c <= Chapters; ++c) if (best[c]) fprintf(out, " %s %d,", c < Chapters ? chapter_name(c) : "(only the name)", best[c]);
        fprintf(out, "\n\n");
        for (uint32_t c : cast) {
            const auto k = knows(c, noon);
            fprintf(out, "**%s, %d, %s**%s\n", utf8(people.name(c, false)).c_str(), people.age(c), kSorts[k.sort], !k.name ? " (has not heard of her)" : !k.face ? " (knows the name, not the face)" : "");
            const auto two = [&](const char* q, Ask a) { const auto e = line(c, noon, a, false); if (!e.empty()) fprintf(out, "- %s %s / %s\n", q, utf8(e).c_str(), utf8(line(c, noon, a, true)).c_str()); };
            two("Who is that?", WhoIsShe); two("To her:", ToHer); two("Heard of her:", AboutIt); two("Said to be:", Bound);
            if (k.face && c % 3 == 0) two("Asks:", Sign);
            if (c % 4 == 1) two("Does not believe it:", Doubt);
        }
        const auto e = facts(cast[2], noon, false), o = facts(cast[2], noon, true);
        fprintf(out, "\nFor a model, about the scholar:\n%s\n%s\n\n", utf8(e).c_str(), utf8(o).c_str());
    }

    // ---- the news of a chapter: finished on a Tuesday at two
    fame::rehearse(bit(Peru) | kTwo, ByProgress);
    const double two = 100 * 1440 + 14 * 60;
    year::g_today = 100;
    fame::rehearse_news(Xian, two);
    const struct { double after; const char* when; int stage; } kAt[] = {{1, "at once", -1}, {4.6 * 60, "that evening, 18.36", Tonight}, {17.5 * 60, "next morning, 7.30", FrontPage}, {3 * 1440, "three days on", Letters}, {12 * 1440, "twelve days on", Window}, {40 * 1440, "forty days on", -1}};
    int before = 0;
    for (const auto& a : kAt) {
        const double minute = two + a.after;
        year::g_today = int(minute / 1440) % 365;
        fame::tick(minute, 1e6 + a.after * 60);
        Story s[4];
        const int k = stories(year::g_today, float(std::fmod(minute, 1440.) / 60), s, 4);
        check((k ? int(s[0].stage) : -1) == a.stage && (!k || s[0].chapter == Xian), "the news in its order");
        int know = 0;
        for (int c = 0; c < n; ++c) know += knows(uint32_t(c), minute).chapters >> Xian & 1;
        check(know >= before, "what is known stays known");
        before = know;
        printf("the temple in China, %s: %d know of it\n", a.when, know);
        if (out) fprintf(out, "%s%s: %d of the town know of it.\n", a.after == 1 ? "# The news of one chapter: the temple in China, finished on a Tuesday at two\n\n- " : "- ", a.when, know);
    }
    if (out) {
        fprintf(out, "\n");
        static const char* const kPage[] = {"Front page", "under it", "Letters", "Half past six", "Wireless", "Teletext", "In a window"};
        for (int p = 0; p < Cutting; ++p) for (int i = 0; i < 4; ++i) { const auto e = print(Xian, Page(p), i, false); if (!e.empty()) fprintf(out, "- %s: %s / %s\n", kPage[p], utf8(e).c_str(), utf8(print(Xian, Page(p), i, true)).c_str()); }
        fclose(out);
    }
    // ---- cost
    fame::rehearse(kOne | kTwo, ByProgress);
    const auto t0 = std::chrono::steady_clock::now();
    float sum = 0;
    for (int i = 0; i < 4000000; ++i) sum += exposure(uint32_t(i * 7919u) % uint32_t(n), noon);
    const auto t1 = std::chrono::steady_clock::now();
    int faces = 0;
    for (int i = 0; i < 200000; ++i) faces += knows(uint32_t(i * 7919u) % uint32_t(n), noon).face;
    const auto t2 = std::chrono::steady_clock::now();
    fame::set_setting(ByProgress);
    const auto t3 = std::chrono::steady_clock::now();
    const auto ns = [](auto a, auto b, double k) { return std::chrono::duration<double, std::nano>(b - a).count() / k; };
    printf("exposure %.1f ns, knows %.0f ns, a change %.2f ms (%.0f %d)\n", ns(t0, t1, 4e6), ns(t1, t2, 2e5), ns(t2, t3, 1e6), sum, faces);
    check(ns(t0, t1, 4e6) < 100, "exposure is cheap");
    printf("%d good, %d bad\nRESULT: %s\n", good, bad, bad ? "FAIL" : "ALL PASS");
    return bad != 0;
}
