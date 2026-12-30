// See city_fame.h.
#define NOMINMAX
#include "city_fame.h"
#include "city_last_train.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <vector>

#include "city_citizens.h"
#include "common.h"
#include "fame_hooks.h"
#include "trek.h" // JOY trek
#include "game_tr1.h"
#include "year.h"

namespace trmod { namespace fame {
namespace {
// ---- the words
enum Kind : uint8_t { Fact, Press_, They, KHeadline, KStand, KLetter, KBulletin, KWireless, KTeletext, KCard, KSay, KDoubt, KFeat, KCutting, KBook, KSaid,
                      KWho, KWhoNo, KToHer, KSign, KThanks, KPity, KAside, KKnowAll, KDisapproves, KReporter, KPhoto, Kinds };
constexpr int kStreet = Chapters;
struct ChapterRow { const char* name; uint8_t game, number, step; uint8_t reach[5]; };     // reach: trade paper set wireless talk, 0..100
struct NameRow { uint8_t chapter; const wchar_t *en, *ko; };
struct Row { uint8_t chapter, kind, sort, step; const wchar_t *en, *ko; };
const ChapterRow kChapter[] = {
#define FAME_CHAPTERS
#include "fame_words.inl"
#undef FAME_CHAPTERS
};
const NameRow kName[] = {
#define FAME_NAMES
#include "fame_words.inl"
#undef FAME_NAMES
};
const Row kRow[] = {
#define FAME_ROWS
#include "fame_words.inl"
#undef FAME_ROWS
};
static_assert(sizeof kChapter / sizeof *kChapter == Chapters, "exploits.txt and city_fame.h have the same chapters");
constexpr int kRows = int(sizeof kRow / sizeof *kRow);
struct LevelRow { uint8_t game, level; struct { const wchar_t *en, *ko; } head, text; };
const LevelRow kLevelRow[] = {
#define FAME_LEVELS
#include "fame_words.inl"
#undef FAME_LEVELS
};
struct Range { int from = 0, n = 0; };
Range g_range[Chapters + 1][Kinds];
void index() {
    static bool done = false;
    if (done) return;
    done = true;
    for (int i = 0; i < kRows; ++i) { Range& r = g_range[kRow[i].chapter][kRow[i].kind]; if (!r.n++) r.from = i; }
}

// ---- small tools
uint32_t mix(uint32_t n) { n ^= n >> 15; n *= 2246822519u; n ^= n >> 13; n *= 3266489917u; return n ^ n >> 16; }
uint32_t dice(uint32_t a, uint32_t b) { return mix(a * 0x9e3779b1u ^ b * 0x85ebca6bu ^ 0x5f3a11c7u); }
float roll(uint32_t a, uint32_t b) { return float(dice(a, b) >> 8) * (1.f / 16777216.f); }
float clamp01(float x) { return x < 0 ? 0.f : x > 1 ? 1.f : x; }

// ------------------------------------------------------------------------------------------------ what she has done
// The game's own book: for each of the three games one uint32, bit level - 1, and a mark that the whole game was finished once. All
// three stand side by side in the program that runs the three games, which reads them with its options: so TR II's and III's are there
// when Home starts. Each game sets a level's bit when it ends (tomb1 0x1778E, tomb2 0x271CE, tomb3 0x3F0CC); and at its title screen it
// also sets the bits of all levels before the furthest save. Games I and II go in one line; in III the middle three may be
// chosen in any order, so a save in Nevada marks London as done although it is not: there a second witness is asked for.
constexpr uint32_t kBits = 0xAA8, kWhole = 0x9D8;
// A level's number is its place in the game's own table of files. After the add-ons come cut scenes (I: 20 to 23, and the
// game sets their bits too), demos and the title.
constexpr uint32_t kValid[3] = {(1u << 25) - 1, (1u << 28) - 1, (1u << 27) - 1};
struct Span { uint8_t game, first, last; };                 // levels, counted from 1
constexpr Span kSpan[Chapters] = {{0, 1, 4}, {0, 5, 9}, {0, 10, 12}, {0, 13, 15}, {0, 16, 17}, {0, 18, 19}, {1, 1, 1}, {1, 2, 4}, {1, 5, 10}, {1, 11, 14}, {1, 15, 17}, {1, 18, 18}, {1, 19, 22}, {1, 23, 23},
                              {2, 1, 4}, {2, 5, 8}, {2, 9, 12}, {2, 13, 15}, {2, 16, 19}, {2, 20, 20}, {2, 21, 26}, {0, 0, 0}};
constexpr bool as_the_regions() {
    for (const regions::Region& r : regions::k_regions) { const Span& s = kSpan[r.chapter]; if (s.game != r.game - 1 || s.first != r.first || s.last != r.last) return false; }
    return true;
}
static_assert(as_the_regions(), "regions.h and the chapters know a region by the same levels");
const char* const kFeat[Chapters] = {"TR1_PERU_CHAPTER", "TR1_GREECE_CHAPTER", "TR1_EGYPT_CHAPTER", "TR1_ATLANTIS_CHAPTER", "TR1_UB_FINISH_EGYPT_CHAPTER", "TR1_UB_FINISH_ALANTIS_CHAPTER",
                                     "TR2_GREAT_WALL_CHAPTER", "TR2_VENICE_CHAPTER", "TR2_OFFSHORE_CHAPTER", "TR2_TIBET_CHAPTER", "TR2_XIAN_CHAPTER", "TR2_HOME_CHAPTER", "TR2G_FINISH_MELNIKOV_CHAPTER",
                                     "TR2G_FINISH_BONUS_LEVEL", "TR3_FINISH_INDIA_CHAPTER", "TR3_FINISH_SOUTH_PACIFIC_CHAPTER", "TR3_FINISH_LONDON_CHAPTER", "TR3_FINISH_NEVADA_CHAPTER",
                                     "TR3_FINISH_ANTARCTICA_CHAPTER", "TR3_FINISH_BONUS_LEVEL", "TR3G_FINISH_LOST_ARTIFACT", nullptr};
const char* const kSmall[] = {"TR1_DONT_HURT_TREX", "TR2_DONT_MOVE_FLOWER_BLOCK", "TR2_OBTAIN_LIBRARY_KEY_WO_MOVING_CHANDELIERS"};       // feat 1, 2, 3 of exploits.txt
struct GameBook { bool there = false; uint32_t bits[3] = {}, whole[3] = {}; };
bool look(const uint8_t* at, GameBook& b) {
    __try {
        for (int i = 0; i < 3; ++i) { b.bits[i] = *reinterpret_cast<const uint32_t*>(at + kBits + 4 * i); b.whole[i] = *reinterpret_cast<const uint32_t*>(at + kWhole + 4 * i); }
        return b.there = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return b.there = false; }
}
GameBook read_book() {
    GameBook b;
    if (!g_base) return b;
    const uint8_t* const at = *reinterpret_cast<uint8_t* const*>(g_base + tr1::RVA_IFACE_PTR);
    if (at) look(at, b);
    return b;
}
}
namespace {
// Two chapters tell of an earlier one in their own words; without that one they are not told.
uint32_t told_whole(uint32_t c) {
    if (!(c & bit(Atlantis))) c &= ~bit(Hive);
    if (!(c & bit(GreatWall))) c &= ~bit(Xian);
    return c;
}
}
// Pure: test/city_fame_test.cpp. Levels need be done neither in order nor all of them: a chapter's last one closes it.
uint32_t from_bits(const uint32_t bits[3], const uint32_t whole[3], uint32_t* begun, const Slot* slots) {
    static const int kMain[3] = {15, 18, 19};
    // The third game's main saves (its add-on is a game of its own), chapter by chapter.
    struct Seen { uint32_t first = ~0u, last = 0; bool end = false; } seen[Chapters];
    uint32_t newest = 0, saved = 0;
    int in = -1;
    if (slots) for (int i = 0; i < 3 * kSlots; ++i) if (const Slot& q = slots[i]; q.number) for (int c = 0; c < Before; ++c) if (kSpan[c].game == i / kSlots && q.level >= kSpan[c].first && q.level <= kSpan[c].last) {
        Seen& w = seen[c];
        w.first = (std::min)(w.first, q.number); w.last = (std::max)(w.last, q.number); w.end = w.end || q.level == kSpan[c].last;
        saved |= bit(c);
        if (c >= India && c <= Antarctica && q.number > newest) { newest = q.number; in = c; }
    }
    const auto left = [&](int c) {                          // is a chapter that may be taken in any order really behind her?
        if (whole[2] || (bits[2] >> 15 & 1) || (saved & bit(Antarctica))) return true;     // the ice comes after all three
        if (!slots || c == in) return false;
        if (seen[c].end) return true;
        if (!(saved & bit(c))) return false;
        for (int o = India; o <= Antarctica; ++o) if (o != c && (saved & bit(o)) && seen[o].first > seen[c].last) return true;     // another was begun after it
        return false;
    };
    uint32_t out = 0, some = 0;
    for (int c = 0; c < Before; ++c) {
        const Span s = kSpan[c];
        uint32_t b = bits[s.game];
        if (b & ~kValid[s.game]) continue;                   // not what we take it for
        if (whole[s.game]) b |= (1u << kMain[s.game]) - 1;
        const uint32_t want = ((1u << s.last) - 1) & ~((1u << (s.first - 1)) - 1);
        if (b & want) some |= bit(c);
        if ((b >> (s.last - 1) & 1) && ((c != Pacific && c != London && c != Nevada) || left(c))) out |= bit(c);
    }
    if (begun) *begun = (some | saved) & ~out;
    return told_whole(out);
}
namespace {
// The saved games, looked at once when Home starts: read only, shared with whoever writes it, and of each only its number and its level.
// There may be several folders; the right one has the same done bits as the game itself (or fewer, if they are newer than the file).
bool read_slots(const uint32_t bits[3], Slot* out) {
    wchar_t base[MAX_PATH];
    const DWORD n = GetEnvironmentVariableW(L"APPDATA", base, MAX_PATH);
    if (!n || n >= MAX_PATH) return false;
    const std::wstring root = std::wstring(base) + L"\\TRX\\";
    std::vector<std::wstring> file = {root + L"savegame.dat"};
    WIN32_FIND_DATAW w;
    if (const HANDLE h = FindFirstFileW((root + L"*").c_str(), &w); h != INVALID_HANDLE_VALUE) {
        do if ((w.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && w.cFileName[0] != L'.') file.push_back(root + w.cFileName + L"\\savegame.dat"); while (FindNextFileW(h, &w));
        FindClose(h);
    }
    constexpr uint32_t kFirst = 0x2000, kSize = 0x6800, kDone = 0x25C, kAll = kFirst + 3 * kSlots * kSize;
    static const uint32_t kLevel[3] = {0x62C, 0x628, 0x8D6};
    uint64_t newest = 0;
    for (const auto& name : file) {
        const HANDLE h = CreateFileW(name.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE) continue;
        std::vector<uint8_t> d(kAll);
        DWORD got = 0;
        FILETIME t = {};
        const bool ok = ReadFile(h, d.data(), kAll, &got, nullptr) && got == kAll && GetFileTime(h, nullptr, nullptr, &t);
        CloseHandle(h);
        const uint64_t at = uint64_t(t.dwHighDateTime) << 32 | t.dwLowDateTime;
        if (!ok || at <= newest) continue;
        const auto word = [&](size_t i) { uint32_t v; memcpy(&v, &d[i], 4); return v; };
        bool same = true;
        for (int g = 0; g < 3; ++g) same = same && !(word(kDone + 4 * size_t(g)) & ~bits[g]);
        if (!same) continue;
        newest = at;
        for (int i = 0; i < 3 * kSlots; ++i) {
            const size_t q = kFirst + size_t(i) * kSize;
            out[i] = word(q + 4) == 1 ? Slot{word(q + 12), d[q + kLevel[i / kSlots]]} : Slot();
        }
    }
    return newest != 0;
}
// The level of the newest save of each game.
void newest_of(const Slot* slots, uint8_t at[3]) {
    for (int g = 0; g < 3; ++g) { uint32_t n = 0; at[g] = 0; if (slots) for (int i = 0; i < kSlots; ++i) if (const Slot& q = slots[g * kSlots + i]; q.number > n) { n = q.number; at[g] = q.level; } }
}
// The achievements, through the library the game has loaded itself. Absent, or not yet answering: nothing.
struct Steam { bool answers = false; uint32_t chapters = 0, small_ = 0; };
Steam ask_steam() {
    Steam s;
    const HMODULE lib = GetModuleHandleW(L"steam_api64.dll");
    if (!lib) return s;
    using Stats = void* (*)();
    using Get = bool (*)(void*, const char*, bool*);
    static const auto stats = reinterpret_cast<Stats>(reinterpret_cast<void*>(GetProcAddress(lib, "SteamAPI_SteamUserStats_v013")));
    static const auto get = reinterpret_cast<Get>(reinterpret_cast<void*>(GetProcAddress(lib, "SteamAPI_ISteamUserStats_GetAchievement")));
    void* const me = stats && get ? stats() : nullptr;
    if (!me) return s;
    for (int c = 0; c < Before; ++c) { bool got = false; if (get(me, kFeat[c], &got)) { s.answers = true; if (got) s.chapters |= bit(c); } }
    for (int i = 0; i < 3; ++i) { bool got = false; if (get(me, kSmall[i], &got) && got) s.small_ |= 1u << i; }
    return s;
}

// ------------------------------------------------------------------------------------------------ the state of it
struct State {
    std::atomic<uint32_t> truth{0}, small_{0}, told{0};     // truth: finished; told: of those, what the news has had out by now
    std::atomic<uint32_t> begun{0};                         // chapters she is in the middle of
    std::atomic<uint8_t> at[3] = {};                        // the level of the newest save of each game; 0: not known
    Slot slot[3 * kSlots];
    int slots = -1;                                         // -1 to be read, 0 could not be, 1 read
    std::atomic<uint32_t> play{~0u};                        // rehearse()
    std::atomic<int> setting{-1}, play_setting{-1}, changes{0}, step{0};
    std::atomic<int64_t> broke[Chapters];                   // minute; -1 long known
    double next = 0, steam_at = 0, minute = 0, seconds = 0;
    std::atomic<int> count{87};
    std::atomic<float> hour{8};
    Steam steam;
    GameBook book;
    bool looked = false;
    // ---- the measure of meetings
    double credit = 0, due = 1, last_met = -1e9, last_glance = -1e9, last_seen = 0;
    int met_day = -1;
    std::vector<uint32_t> met_today;
    int signed_n = 0;
};
State st;
const citizens::Citizens* g_book = nullptr;
std::atomic<Reader> g_reader{nullptr};

struct Row_ { uint8_t habit[6]; uint8_t sort, kid, score, reach; };        // of a citizen: habit as Habits; score: how likely he is to know her face, 0..255; reach: exposure()
std::vector<Row_> g_who;
std::mutex g_who_lock;                                      // while it is made anew
std::atomic<bool> g_have{false};
uint8_t g_face_at = 255, g_name_at = 255;                   // from which score on

int year_day(double minute) { return int(std::floor(minute / 1440.)); }
double evening(double broke) { const double d = std::floor(broke / 1440.) * 1440. + 18.5 * 60; return broke <= d ? d : d + 1440; }       // half past six
double morning(double broke) { const double e = evening(broke); return std::floor(e / 1440.) * 1440. + 1440 + 5 * 60; }                 // the paper is on the mat

uint32_t bits_now() {
    if (setting() == Nobody) return 0;
    return done() | bit(Before);
}
int step_of(uint32_t bits) {
    int s = 0;
    for (int c = 0; c < Before; ++c) if (bits >> c & 1) s = (std::max)(s, int(kChapter[c].step));
    // The last steps belong to a whole game: a chapter alone does not carry that far.
    const uint32_t two = bit(GreatWall) | bit(Venice) | bit(Rig) | bit(Tibet) | bit(Xian) | bit(HomeAgain), three = bit(India) | bit(Pacific) | bit(London) | bit(Nevada) | bit(Antarctica);
    if (s == 5 && (bits & three) != three) s = 4;
    if (s == 4 && (bits & two) != two && !(bits & (bit(London) | bit(Nevada) | bit(Antarctica) | bit(Artifact)))) s = 3;
    return s;
}
constexpr float kFace[6] = {.05f, .09f, .17f, .30f, .50f, .80f}, kNamed[6] = {.25f, .32f, .48f, .68f, .88f, .97f};

// ---- habits: of CITIZENS if they are there, else a guess
void guess(uint32_t c, Habits& h) {
    const int age = g_book ? g_book->age(c) : 16 + int(dice(c, 1) % 66);
    const char* const look = g_book ? g_book->look(c, true) : "man";
    const auto near_ = [&](int mid, int wide, uint32_t salt) { const float t = roll(c, salt) + roll(c, salt + 50) - 1; return uint8_t((std::min)(100, (std::max)(0, mid + int(t * float(wide))))); };
    h.set = near_(age < 16 ? 62 : age > 62 ? 64 : 48, 45, 2);
    h.paper = near_(age < 16 ? 8 : age < 30 ? 28 : age > 55 ? 62 : 45, 40, 3);
    h.wireless = near_(age > 40 ? 46 : 32, 40, 4);
    h.talk = near_(48, 40, 5);
    h.books = near_(28, 45, 6);
    h.trade = near_(14, 26, 7);
    h.sort = Anybody;
    const uint32_t d = dice(c, 9) % 100;
    if (age < 16) h.sort = Pupil;
    else if (strstr(look, "police")) h.sort = Police;
    else if (!strcmp(look, "docker")) h.sort = Docker;
    else if (age > 64) h.sort = d < 70 ? Old : Anybody;
    else if (age < 21) h.sort = Young;
    else if (d < 3) { h.sort = Scholar; h.trade = 85; h.books = 80; }
    else if (d < 4) h.sort = Clergy;
    else if (d < 5) { h.sort = Dealer; h.trade = 70; }
    else if (d < 6) { h.sort = Press; h.paper = 95; }
    else if (d < 18) h.sort = Shop;
    else if (d < 24) h.sort = Traveller;
    else if (d < 28) h.sort = Envious;
}
// Citizens::reach(): from the build on that has it. Roads there: television, paper, wireless, cinema, books, talk.
template <class C> auto reach_of(const C& book, uint32_t c, Habits& h, int) -> decltype(book.reach(c), bool()) {
    const auto r = book.reach(c);
    int all = 0;
    for (const auto& q : r.road) all += int(q);
    if (!all) return false;                                 // an older citizens.dat
    h.set = uint8_t(r.road[0]); h.paper = uint8_t(r.road[1]); h.wireless = uint8_t(r.road[2]); h.books = uint8_t(r.road[4]); h.talk = uint8_t(r.road[5]);
    h.sort = r.sort < Sorts ? uint8_t(r.sort) : uint8_t(Anybody);
    const int keen = int(r.interest);
    h.trade = uint8_t(h.sort == Scholar ? (std::max)(80, keen) : h.sort == Dealer ? (std::max)(60, keen) : keen / 4);
    return true;
}
template <class C> bool reach_of(const C&, uint32_t, Habits&, long) { return false; }
float exposed(const Row_& w, int c) {                       // to one chapter, by all roads
    const uint8_t* const r = kChapter[c].reach;             // trade paper set wireless talk
    const float p[5] = {float(w.habit[5]) * r[0], float(w.habit[1]) * r[1], float(w.habit[0]) * r[2], float(w.habit[2]) * r[3], float(w.habit[3]) * r[4]};
    float no = 1;
    for (float q : p) no *= 1 - clamp01(q * 1e-4f * 1.25f);
    return 1 - no;
}
// The town ranked by how much of her reaches whom; then the shares cut it: the lovers of television first, then the paper's readers.
void rank() {
    const int n = int(g_who.size());
    if (!n) return;
    const int s = st.step.load();
    const uint32_t bits = st.told.load();
    std::vector<uint8_t> grown;
    std::vector<float> a(size_t(n), 0.f), v(size_t(n), 0.f), ga, gv;       // how much reaches him by reading, by television; those of the grown-ups in order
    grown.reserve(size_t(n)); ga.reserve(size_t(n)); gv.reserve(size_t(n));
    for (int i = 0; i < n; ++i) {
        Row_& w = g_who[size_t(i)];
        const float set = w.habit[0], paper = w.habit[1], wireless = w.habit[2], talk = w.habit[3], books = w.habit[4], trade = w.habit[5];
        const float luck = 85.f * roll(uint32_t(i), 21);
        a[size_t(i)] = clamp01(((.40f * paper + .25f * trade + .20f * books + .15f * talk) * 1.7f + luck) / 255);        // before the news has her one has to read
        v[size_t(i)] = clamp01(((.58f * set + .22f * paper + .09f * wireless + .11f * talk) * 1.7f + luck) / 255);
        if (!w.kid) { ga.push_back(a[size_t(i)]); gv.push_back(v[size_t(i)]); }
    }
    std::sort(ga.begin(), ga.end()); std::sort(gv.begin(), gv.end());
    const auto place_ = [](const std::vector<float>& g, float x) { return g.empty() ? 0.f : float(std::lower_bound(g.begin(), g.end(), x) - g.begin()) / float(g.size()); };
    for (int i = 0; i < n; ++i) {
        Row_& w = g_who[size_t(i)];
        const float pa = place_(ga, a[size_t(i)]);
        // Whoever knew her from reading goes on knowing her when television begins to show her to the others.
        float q = pa;
        if (s >= 3) q = (std::max)(place_(gv, v[size_t(i)]), pa >= 1 - kFace[2] ? .97f + .03f * pa : pa >= 1 - kNamed[2] ? .72f + .1f * pa : 0.f);
        if (w.kid == 3 && s >= 1) q = (std::max)(q, .86f + .14f * roll(uint32_t(i), 22));
        w.score = w.kid == 2 ? uint8_t(0) : uint8_t(1 + 253.9f * clamp01(q));
        if (!w.kid) grown.push_back(w.score);
    }
    if (grown.empty()) return;
    std::sort(grown.begin(), grown.end());
    const auto cut = [&](float share_) { const size_t k = size_t((1 - share_) * float(grown.size())); return k >= grown.size() ? uint8_t(255) : grown[k]; };
    const bool nobody = setting() == Nobody;
    g_face_at = nobody ? 255 : cut(share()); g_name_at = nobody ? 255 : cut(named());
    for (int i = 0; i < n; ++i) {
        Row_& w = g_who[size_t(i)];
        // 0..1: nothing below the name, a half where the face begins, all of it at the top; then what of the chapters could have reached him.
        float e = 0;
        if (!nobody && w.score >= g_name_at)
            e = w.score >= g_face_at ? .50f + .35f * float(w.score - g_face_at) / (std::max)(1.f, 255.f - g_face_at) : .12f + .38f * float(w.score - g_name_at) / (std::max)(1.f, float(g_face_at - g_name_at));
        float most = 0;
        for (int c = 0; c < Chapters; ++c) if (bits >> c & 1) most = (std::max)(most, exposed(w, c));
        w.reach = uint8_t(255 * clamp01(e * (.75f + .4f * most)));
    }
}
void people() {                                             // control thread
    const std::lock_guard<std::mutex> hold(g_who_lock);
    const int n = g_book && g_book->ready() ? g_book->citizens() : int(g_who.size());
    g_who.resize(size_t(n));
    const Reader r = g_reader.load();
    for (int i = 0; i < n; ++i) {
        Habits h;
        if (!(r && r(uint32_t(i), h)) && !(g_book && reach_of(*g_book, uint32_t(i), h, 0))) guess(uint32_t(i), h);
        Row_& w = g_who[size_t(i)];
        const uint8_t from[6] = {h.set, h.paper, h.wireless, h.talk, h.books, h.trade};
        memcpy(w.habit, from, 6);
        w.sort = h.sort < Sorts ? h.sort : uint8_t(Anybody);
        const int age = g_book ? g_book->age(uint32_t(i)) : 30;
        w.kid = uint8_t(age < 5 ? 2 : age < 16 ? 1 + 2 * (age == 9) : 0);          // 2: too small for it; 3: Miss Penhale's class, whom she let hold the rope
        if (w.kid) w.sort = Pupil; else if (w.sort == Pupil) w.sort = Young;
    }
    rank();
    g_have = n > 0;
}
void renew() {                                              // something above has changed
    uint32_t told = bits_now();
    for (int c = 0; c < Before; ++c) if (const int64_t b = st.broke[c]; b >= 0 && st.minute < evening(double(b))) told &= ~bit(c);
    st.told = told;
    const int set = setting();
    st.step = set == World ? 5 : set == Nobody ? 0 : step_of(told);
    { const std::lock_guard<std::mutex> hold(g_who_lock); rank(); }
    ++st.changes;
}
// What is kept of it with the year (year.h): which were seen finished, and when the news of each broke.
constexpr int kSeen = 3, kBegun = 4, kBroke = 8;            // places in Kept::reserve
void remember(uint32_t bits) {
    auto& k = year::kept();
    const uint32_t seen = uint32_t(k.reserve[kSeen]);
    const bool first = k.reserve[kBegun] == 0;              // the town has never been seen before: all of it is long known
    const uint32_t fresh = first ? 0 : bits & ~seen & ~bit(Before);
    int last = -1;
    for (int c = 0; c < Before; ++c) if (fresh >> c & 1) last = c;
    for (int c = 0; c < Before; ++c) {
        if (first && (bits >> c & 1)) k.reserve[kBroke + c] = 0;
        // Several at once: the last of them is the news of tonight, the others were it while she was away.
        if (fresh >> c & 1) k.reserve[kBroke + c] = int32_t((std::max)(1., st.minute - (c == last ? 0 : 8 * 1440) + 1));
        st.broke[c] = (bits >> c & 1) && k.reserve[kBroke + c] > 0 ? int64_t(k.reserve[kBroke + c]) - 1 : -1;
    }
    if (first || fresh) { k.reserve[kBegun] = 1; k.reserve[kSeen] = int32_t(seen | (bits & ~bit(Before))); year::keep(); }
    if (last >= 0) log("fame: news of %s, in the evening", kChapter[last].name);
}

// ---- choosing words
int pick(int chapter, int kind, int sort, int step, uint32_t salt) {        // a row of that kind for that sort, else for anybody; -1
    index();
    const Range r = g_range[chapter][kind];
    for (int pass = 0; pass < 2; ++pass) {
        const int want = pass ? int(Anybody) : sort;
        int best = -1, n = 0, found = -1;
        for (int i = r.from; i < r.from + r.n; ++i) if (kRow[i].sort == want && kRow[i].step <= step && kRow[i].step > best) best = kRow[i].step;
        if (best < 0) continue;
        for (int i = r.from; i < r.from + r.n; ++i) if (kRow[i].sort == want && kRow[i].step == best && mix(salt) % uint32_t(++n) == 0) { found = i; salt = salt * 31 + 7; }
        if (found >= 0) return found;
    }
    return -1;
}
std::wstring text(int row, bool ko) { return row < 0 ? std::wstring() : std::wstring(ko ? kRow[row].ko : kRow[row].en); }
bool who(uint32_t citizen, Row_& out) {
    if (!g_have.load()) return false;
    const std::lock_guard<std::mutex> hold(g_who_lock);
    if (citizen >= g_who.size()) return false;
    out = g_who[citizen];
    return true;
}
// When a chapter reached him by one road, minutes; a huge number: never. long_: it was old when the town was first seen.
double reached(uint32_t citizen, const Row_& w, int c, Way* way) {
    const uint8_t* const r = kChapter[c].reach;
    const float p[5] = {float(w.habit[5]) * r[0], float(w.habit[1]) * r[1], float(w.habit[0]) * r[2], float(w.habit[2]) * r[3], float(w.habit[3]) * r[4]};
    static const Way kWay[5] = {ByTrade, ByPaper, BySet, ByWireless, ByTalk};
    const int64_t b = st.broke[c].load();
    double best = 1e18;
    for (int i = 0; i < 5; ++i) {
        const float d = roll(citizen, uint32_t(c * 8 + i) + 100), q = clamp01(p[i] * 1e-4f * 1.25f);
        if (d >= q) continue;
        const float later = d / (std::max)(q, .001f);        // within the road: the keen ones first
        double at = -1;
        if (b >= 0) {
            const double e = evening(double(b)), m = morning(double(b));
            at = i == 0 ? m + (3 + 18 * later) * 1440 : i == 1 ? m + 60 + 500 * later : i == 2 ? e + (later < .7f ? 12 : 12 + 210) : i == 3 ? m + 90 + 300 * later : m + (.15 + 5.5 * later) * 1440;
        }
        if (at < best) { best = at; if (way) *way = kWay[i]; }
    }
    if (w.sort == Pupil && best < 1e18 && way && *way != BySet) *way = BySchool;
    return best;
}
void cut_to(std::wstring& s, size_t most) {
    if (s.size() <= most) return;
    size_t k = s.find_last_of(L".!?", most - 1);
    s.resize(k == std::wstring::npos || k < most / 2 ? most : k + 1);
}
}

// ==================================================================================================== what is asked
const char* chapter_name(int c) { return c >= 0 && c < Chapters ? kChapter[c].name : ""; }
uint32_t finished() { return bits_now(); }
uint32_t under_way() { return setting() == ByProgress ? st.begun.load() & ~bits_now() : 0; }
uint32_t done() { return told_whole(trek::resolve(st.truth.load())); } // JOY trek
uint32_t begun() { return done() | st.begun.load(); }
bool finished(Chapter c) { return c < Chapters && (bits_now() >> c & 1); }
int step() { return st.step.load(); }
float share() { return kFace[st.step.load()]; }
float named() { return kNamed[st.step.load()]; }
double broke(int c) { return c >= 0 && c < Before && finished(Chapter(c)) ? double(st.broke[c].load()) : -1; }
int setting() {
    if (const int p = st.play_setting.load(); p >= 0) return p;
    int s = st.setting.load();
    if (s < 0) { s = (std::min)(int(Settings) - 1, (std::max)(0, cfg_int(L"city", L"fame", 0))); st.setting = s; }
    return s;
}
void set_setting(int i) {
    i = (i % Settings + Settings) % Settings;
    st.setting = i;
    if (!cfg_testing()) cfg_set_int(L"city", L"fame", i);
    renew();
}
int changes() { return st.changes.load(); }

Knows knows(uint32_t citizen, double minute) {
    Knows k;
    Row_ w;
    if (!who(citizen, w)) return k;
    k.sort = w.sort;
    k.exposure = float(w.reach) / 255;
    if (setting() == Nobody) return k;
    k.name = w.kid != 2 && w.score >= g_name_at;
    k.face = k.name && w.score >= g_face_at;
    if (!k.name) return k;
    const uint32_t bits = w.kid == 2 ? 0 : st.told.load() & bits_now();
    double latest = -2;
    float most = 0;
    for (int c = 0; c < Chapters; ++c) {
        if (!(bits >> c & 1)) continue;
        Way way = NoWay;
        const double at = reached(citizen, w, c, &way);
        if (at > minute) continue;
        k.chapters |= bit(c);
        // What he brings up: news first, then what is nearest to his heart; the small old journeys only if there is nothing else.
        const float dear = exposed(w, c) + .5f * roll(citizen, uint32_t(c) + 300) + .05f * float(kChapter[c].step) - (c == Before ? 1.f : 0.f);
        if (at > latest + .5 || (at >= latest - .5 && dear > most)) { latest = (std::max)(at, -1.); most = dear; k.best = uint8_t(c); k.way = way; }
    }
    if (k.way == NoWay) k.way = ByTalk;
    const float into = k.best < Chapters ? exposed(w, k.best) : 0;
    k.depth = uint8_t(k.best >= Chapters ? 0 : w.sort == Scholar ? 3 : into > .62f || w.habit[4] > 70 ? 2 : 1);
    if (k.best < Chapters && k.depth < 2 && roll(citizen, uint32_t(k.best) + 400) < .38f) k.wrong = k.best;        // he has it as the papers had it
    return k;
}
float exposure(uint32_t citizen, double) {
    return g_have.load(std::memory_order_relaxed) && citizen < g_who.size() ? float(g_who[citizen].reach) * (1.f / 255) : 0.f;
}
bool recognises(uint32_t citizen, double minute, const Sight& s) {
    Row_ w;
    if (setting() == Nobody || !who(citizen, w) || w.score < g_face_at) return false;
    float p = s.metres < 3 ? 1.f : clamp01(1 - (s.metres - 3) / 15);
    p *= 1 - .30f * clamp01(s.rain * 1.6f);
    p *= 1 - .50f * clamp01(s.dark);
    p *= 1 - .75f * clamp01(s.fog);
    p *= 1 - .45f * clamp01(float(s.crowd) / 14);
    if (s.back) p *= .35f;                                  // there is still the plait
    if (s.helmet) p *= .06f;
    if (s.poster) p = 1 - (1 - p) * .35f;
    return roll(citizen, uint32_t(int64_t(minute / 60)) + 5000) < p;
}

namespace {
int said_row(int c) {                                       // of the level her newest save stands in, else of the chapter; -1
    index();
    const Range r = g_range[c][KSaid];
    int found = -1;
    for (int i = r.from; i < r.from + r.n; ++i) if (!kRow[i].step || kRow[i].step == st.at[kSpan[c].game]) found = found < 0 || kRow[i].step ? i : found;
    return found;
}
}
std::wstring line(uint32_t citizen, double minute, Ask what, bool ko) {
    const Knows k = knows(citizen, minute);
    if (Row_ w; who(citizen, w) && w.kid == 2) return L"";
    const int s = step();
    const uint32_t salt = dice(citizen, uint32_t(what) * 77u + uint32_t(int64_t(minute / 720)));
    switch (what) {
    case WhoIsShe: {
        if (!k.face) return text(pick(kStreet, KWhoNo, k.sort, 9, salt), ko);      // who only knows the name does not know that this is she
        return text(pick(kStreet, KWho, k.sort, s, salt), ko);
    }
    case ToHer: return text(pick(kStreet, KToHer, k.face ? int(k.sort) : int(Anybody), k.face ? s : 0, k.face ? salt : 1u), ko);
    case AboutIt: {
        if (k.best >= Chapters) return line(citizen, minute, Bound, ko);
        if (k.best == Peru && (st.small_ & 1) && k.depth > 1 && salt % 3 == 0) return text(pick(Peru, KFeat, Anybody, 1, salt), ko);
        if (k.best == Venice && (st.small_ & 6) && k.depth > 1 && salt % 3 == 0) return text(pick(Venice, KFeat, Anybody, st.small_ & 4 ? 3 : 2, salt), ko);
        return text(pick(k.best, KSay, k.sort, 9, salt), ko);
    }
    case Doubt: return k.best >= Chapters ? std::wstring() : text(pick(k.best, KDoubt, k.sort, 9, salt), ko);
    case Sign: return k.face ? text(pick(kStreet, KSign, k.sort, s, salt), ko) : std::wstring();
    case Thanks: return text(pick(kStreet, KThanks, k.sort, s, salt), ko);
    case Pity: return text(pick(kStreet, KPity, k.sort, s, salt), ko);
    case Aside: return k.face ? text(pick(kStreet, KAside, k.sort, s, salt), ko) : std::wstring();
    case Bound: {
        // Each has heard of one: where a newest save lies, if there is such a one.
        uint32_t some = 0, fresh = 0;
        for (int i = 0; i < Before; ++i) if ((under_way() >> i & 1) && said_row(i) >= 0) { some |= bit(i); const int l = st.at[kSpan[i].game]; if (l >= kSpan[i].first && l <= kSpan[i].last) fresh |= bit(i); }
        if (fresh) some = fresh;
        int n = 0, c = -1;
        for (int i = 0; i < Before; ++i) if (some >> i & 1 && mix(citizen * 31u + 5u) % uint32_t(++n) == 0) c = i;
        return k.name && c >= 0 ? text(said_row(c), ko) : std::wstring();
    }
    default: return L"";
    }
}
std::wstring words(uint32_t citizen, double minute, Meeting how, bool ko) {
    const auto of = [&](int kind) { return text(pick(kStreet, kind, knows(citizen, minute).sort, (std::max)(1, step()), dice(citizen, uint32_t(kind) * 131u + uint32_t(int64_t(minute / 1440)))), ko); };
    switch (how) {
    case Nudge: return line(citizen, minute, Aside, ko);
    case AsksName: return line(citizen, minute, Sign, ko);
    case ChildStares: return line(citizen, minute, ToHer, ko);
    case Photograph: return of(KPhoto);
    case KnowAll: return of(KKnowAll);
    case Disapproves: return of(KDisapproves);
    case Reporter: return of(KReporter);
    default: return L"";
    }
}
std::wstring facts(uint32_t citizen, double minute, bool ko) {
    const Knows k = knows(citizen, minute);
    if (!k.name) return L"";
    index();
    const wchar_t* const only = ko ? L"\uadf8 \ubc16\uc758 \uc77c\uc740 \uc5b4\ub834\ud48b\uc774\ub9cc \uc548\ub2e4. \uc7a5\uc18c\ub098 \uc774\ub984\uc740 \ub300\uc9c0 \uc54a\ub294\ub2e4." : L"Anything else she did: only vaguely heard of; name no places.";
    const std::wstring now = line(citizen, minute, Bound, ko), heard = now.empty() ? now : (ko ? L"\uc18c\ubb38: " : L"Hearsay: ") + now + L"\n";
    if (k.best >= Chapters) return std::wstring(ko ? L"\ub77c\ub77c\ub97c \uc774\ub984\ub9cc \uc548\ub2e4.\n" : L"Knows her by name only.\n") + heard + only;
    const uint32_t salt = dice(citizen, k.best + 600u);
    const bool she = g_book && g_book->woman(citizen);
    const auto one = [&](int kind) { const Range r = g_range[k.best][kind]; return r.n ? std::wstring(ko ? kRow[r.from + int(salt % uint32_t(r.n))].ko : kRow[r.from + int(salt % uint32_t(r.n))].en) : std::wstring(); };
    std::wstring out;
    const size_t room = 400 - wcslen(only) - heard.size() - 2;
    if (k.wrong != 0xFF) {
        out = one(Press_);                                  // he has only the papers' version: the first sentence of it is what he would say
        const size_t dot = out.find(L". ");
        if (dot != std::wstring::npos) out.resize(dot + 1);
        out += ko ? L" (\ubcf8\uc778\uc740 \uc774\ub807\uac8c \uc54c\uace0 \uc788\ub2e4.)" : she ? L" (She believes this.)" : L" (He believes this.)";
    } else {
        out = (ko ? L"\uc0ac\uc2e4: " : L"True: ") + one(Fact);
        const std::wstring they = one(They);
        if (out.size() + they.size() + 30 < room) out += L"\n" + they + (ko ? L" (\ubcf8\uc778\uc740 \ubbff\uc9c0 \uc54a\ub294\ub2e4.)" : she ? L" (She does not believe it.)" : L" (He does not believe it.)");
    }
    cut_to(out, room);
    return out + L"\n" + heard + only;
}
bool spoils(const wchar_t* s) {
    std::wstring low(s ? s : L"");
    for (wchar_t& c : low) if (c >= L'A' && c <= L'Z') c = wchar_t(c + 32);
    const uint32_t may = bits_now();
    const auto letter = [](wchar_t c) { return c >= L'a' && c <= L'z'; };
    for (const NameRow& n : kName) {
        if (may >> n.chapter & 1) continue;
        // A name that an open chapter has too gives nothing away.
        bool shared = false;
        for (const NameRow& o : kName) shared = shared || ((may >> o.chapter & 1) && !wcscmp(o.en, n.en));
        if (shared) continue;
        // Where she is said to be may be said again.
        if (const int r = under_way() >> n.chapter & 1 ? said_row(n.chapter) : -1; r >= 0) {
            std::wstring said = kRow[r].en;
            for (wchar_t& c : said) if (c >= L'A' && c <= L'Z') c = wchar_t(c + 32);
            if (said.find(n.en) != std::wstring::npos) continue;
        }
        if (low.find(n.ko) != std::wstring::npos) return true;
        for (size_t i = 0; (i = low.find(n.en, i)) != std::wstring::npos; ++i) if ((!i || !letter(low[i - 1])) && !letter(i + wcslen(n.en) < low.size() ? low[i + wcslen(n.en)] : L' ')) return true;
    }
    return false;
}

// ==================================================================================================== level by level
// kept().news: 6 7 8 the levels seen finished, 9 10 what goes into the paper: (game * 32 + level) | the day of it << 8, 11 begun.
namespace {
constexpr int kLevelSeen = 6, kLevelNews = 9, kLevelBegun = 11;
int paper_after(int count, float hour) { return hour < 5 ? count : count + 1; }          // what happens now stands in the paper of that day
void put_level(int game, int level) {
    auto& k = year::kept();
    const int32_t v = (game * 32 + level) | paper_after(st.count, st.hour) << 8;
    if ((k.news[kLevelNews] >> 8) == (v >> 8)) k.news[kLevelNews + 1] = k.news[kLevelNews];       // two in one day
    k.news[kLevelNews] = v;
    ++st.changes;
}
// bits: the game's own words; done: the chapters that are really behind her; slots: her saved games, null unread.
void levels(const uint32_t bits[3], uint32_t done, const uint8_t at[3], bool slots) {
    auto& k = year::kept();
    const bool first = !k.news[kLevelBegun];
    bool any = first;
    for (int g = 0; g < 3; ++g) {
        const uint32_t now = bits[g] & kValid[g], fresh = now & ~uint32_t(k.news[kLevelSeen + g]);
        if (!fresh) continue;
        any = true;
        k.news[kLevelSeen + g] = int32_t(now | uint32_t(k.news[kLevelSeen + g]));
        if (first) continue;
        // A title screen fills in many at once; then only the last of them is news, if she has been there at all.
        int last = 0;
        for (int l = 1; l <= 26; ++l) if (fresh >> (l - 1) & 1) {
            const int c = level_of(g, l);
            if (c < 0 || (!(done >> c & 1) && slots && at[g] < l) || (c == Hive && !(done & bit(Atlantis)))) continue;
            for (const auto& q : kLevelRow) if (q.game == g && q.level == l) last = l;
        }
        if (last) { put_level(g, last); log("fame: level %d of %d is done: in the paper tomorrow", last, g + 1); }
    }
    if (any) { k.news[kLevelBegun] = 1; year::keep(); }
}
}
int level_of(int game, int level) { for (int c = 0; c < Before; ++c) if (kSpan[c].game == game && level >= kSpan[c].first && level <= kSpan[c].last) return c; return -1; }
bool level_news(int day, bool ko, std::wstring& head, std::wstring& text) {
    if (setting() != ByProgress) return false;
    const auto& k = year::kept();
    for (int i = 0; i < 2; ++i) {
        const int32_t v = k.news[kLevelNews + i];
        const int on = v >> 8, g = v >> 5 & 7, l = v & 31;
        const int chapter = level_of(g, l); // JOY trek
        if (g == 1 && chapter >= 0 && !finished(Chapter(chapter))) continue;
        if (!v || on % year::kDays != day || std::abs(on - st.count) > 30) continue;
        for (const auto& q : kLevelRow) if (q.game == g && q.level == l) { head = ko ? q.head.ko : q.head.en; text = ko ? q.text.ko : q.text.en; return true; }
    }
    return false;
}
void rehearse_level(int game, int level) { put_level(game, level); }

// ==================================================================================================== meeting her
float meetings() { static const float m[6] = {.12f, .25f, .5f, 1.f, 2.f, 4.f}; return setting() == Nobody ? 0.f : m[st.step.load()]; }
Meeting meeting(uint32_t citizen, double minute, double seconds, const Her& her, const Sight& s) {
    // Credit grows while she walks; a meeting costs one, and how much has to have gathered is drawn anew each time.
    const double dt = (std::min)(3., (std::max)(0., seconds - st.last_seen));
    st.last_seen = seconds;
    const bool walks = her.speed > .3f && her.speed < 3.2f && !her.riding && !her.inside;
    if (walks) st.credit += dt * meetings() / 900.;
    if (her.riding || her.talking || her.armed || her.speed >= 3.2f || !recognises(citizen, minute, s)) return NoMeeting;
    const int day = year_day(minute);
    if (day != st.met_day) { st.met_day = day; st.met_today.clear(); }
    if (std::find(st.met_today.begin(), st.met_today.end(), citizen) != st.met_today.end()) return NoMeeting;
    if (st.credit >= st.due && seconds - st.last_met > 120 && s.metres < 5) {
        Row_ w;
        if (!who(citizen, w)) return NoMeeting;
        const uint32_t d = dice(citizen, uint32_t(day) + 7000) % 100;
        if (w.sort == Pupil) return d < 60 ? ChildStares : AsksName;
        if (w.sort == Press && st.step >= 1) return Reporter;
        if (w.sort == Scholar) return d < 60 ? Disapproves : Nudge;
        if (st.step == 0) return AsksName;                  // a handful, and they have read the book
        return d < 42 ? Nudge : d < 72 ? AsksName : d < 86 ? Photograph : KnowAll;
    }
    if (seconds - st.last_glance > 20 && dice(citizen, uint32_t(int64_t(minute / 30)) + 8000) % 100 < 45) return Glance;
    return NoMeeting;
}
void met(uint32_t citizen, double minute, Meeting what) {
    if (what == NoMeeting) return;
    const int day = year_day(minute);
    if (day != st.met_day) { st.met_day = day; st.met_today.clear(); }
    if (st.met_today.size() < 200) st.met_today.push_back(citizen);
    if (what == Glance) { st.last_glance = st.last_seen; return; }
    st.last_met = st.last_seen;
    st.credit = 0;
    st.due = .35 + 1.3 * roll(citizen, uint32_t(int64_t(minute)));       // one on the average
}
void signed_(uint32_t citizen, double minute, bool yes) {
    if (yes) ++st.signed_n;
    log("fame: citizen %u at %.0f %s", citizen, minute, yes ? "has her name" : "has not");
}

// ==================================================================================================== the news
int stories(int day, float hour, Story* out, int room) {
    // The day of the year and the hour are those of the town's clock now, or of a day close to it.
    const int today = year::today();
    int apart = day - today;
    if (apart > 180) apart -= 365;
    if (apart < -180) apart += 365;
    const double minute = std::floor(st.minute / 1440.) * 1440. + apart * 1440. + hour * 60.;
    Story all[Chapters];
    int n = 0;
    for (int c = 0; c < Before; ++c) {
        const int64_t b = st.broke[c].load();
        if (b < 0 || !finished(Chapter(c))) continue;
        const double e = evening(double(b)), m = morning(double(b)), after = (minute - m) / 1440.;
        if (minute < e || after > 21) continue;
        const uint8_t stage = uint8_t(minute < m ? Tonight : after < .8 ? FrontPage : after < 2 ? Talk : after < 7 ? Letters : Window);
        all[n++] = {uint8_t(c), stage, double(b)};
    }
    std::sort(all, all + n, [](const Story& a, const Story& b) { return a.broke > b.broke; });
    n = (std::min)(n, room);
    for (int i = 0; i < n; ++i) out[i] = all[i];
    return n;
}
std::wstring print(int chapter, Page where, int which, bool ko) {
    static const uint8_t kind[Pages] = {KHeadline, KStand, KLetter, KBulletin, KWireless, KTeletext, KCard, KCutting, KBook, Fact};
    if (chapter < 0 || chapter >= Chapters || !finished(Chapter(chapter)) || where >= Pages) return L"";
    index();
    const Range r = g_range[chapter][kind[where]];
    return which >= 0 && which < r.n ? text(r.from + which, ko) : std::wstring();
}

namespace {
// What the televisions, the text service and the wireless carry of it (fame_hooks.h).
bool on_air(int day, float hour, int what, unsigned which, Item& out) {
    if (what == OnWireless && which == 0 && lasttrain::printed(day)) {
        const int line = day%2 ? lasttrain::Radio : lasttrain::Director;
        out = {lasttrain::word(line,false),lasttrain::word(line,true)};
        return true;
    }
    Story s;
    if (!stories(day, hour, &s, 1)) return false;
    if (what == OnText) {
        if (s.stage > Letters) return false;
        out = {print(s.chapter, Teletext, 0, false), print(s.chapter, Teletext, 0, true)};
        return !out.en.empty();
    }
    if (what == OnSet) {                                    // half past six, that evening and the next, a sentence at a time
        if (hour < 18.5f || hour > 19.f || s.stage > Talk) return false;
        const std::wstring en = print(s.chapter, Bulletin, 0, false).empty() ? print(s.chapter, Standfirst, 0, false) : print(s.chapter, Bulletin, 0, false),
                           ko = print(s.chapter, Bulletin, 0, true).empty() ? print(s.chapter, Standfirst, 0, true) : print(s.chapter, Bulletin, 0, true);
        const auto parts = [](const std::wstring& t) {
            std::vector<std::wstring> p;
            for (size_t i = 0; i < t.size();) {
                size_t k = i;
                do { k = t.find_first_of(L".?!", k); if (k == std::wstring::npos) { k = t.size(); break; } ++k; while (k < t.size() && (t[k] == L'"' || t[k] == L'\'' || t[k] == L'.')) ++k; } while (k < t.size() && k - i < 40);
                p.push_back(t.substr(i, k - i));
                i = k;
                while (i < t.size() && t[i] == L' ') ++i;
            }
            return p;
        };
        const auto e = parts(en), k = parts(ko);
        if (e.empty() || k.empty()) return false;
        const size_t i = which / 2 % e.size();
        out = {e[i], k[i * k.size() / e.size()]};             // the languages need not have the same number of sentences
        return !out.en.empty();
    }
    if (hour < 6 || hour > 20 || s.stage > Talk || which % 3) return false;       // every third time there is something to say
    out = {print(s.chapter, Wireless, 0, false), print(s.chapter, Wireless, 0, true)};
    return !out.en.empty();
}
}
// ==================================================================================================== the machine
void reader(Reader r) { g_reader = r; if (g_have.load()) { people(); ++st.changes; } }
void open(const citizens::Citizens* book) {
    index();
    g_book = book;
    for (auto& b : st.broke) b = -1;
    people();
    st.next = 0;
    st.slots = -1;
    st.looked = false;                                      // the news and its hours are looked up again
    hooks().news = &on_air;
}
void close() {
    hooks().news = nullptr;
    g_have = false;
    g_book = nullptr;
    const std::lock_guard<std::mutex> hold(g_who_lock);
    g_who.clear();
}
static std::atomic<ULONGLONG> g_fed{0};
bool fed() { return GetTickCount64() - g_fed.load() < 1000; }
void tick(double minute, double seconds) {
    g_fed = GetTickCount64();
    const double was = st.minute;
    st.minute = minute; st.seconds = seconds;
    st.count = 87 + int(std::floor(minute / 1440.)); st.hour = float(minute - std::floor(minute / 1440.) * 1440.) / 60.f;      // as year::count(), year::hour()
    // The evening news or the morning paper has just come out.
    for (int c = 0; c < Before; ++c) if (const int64_t b = st.broke[c]; b >= 0) if ((was < evening(double(b)) && minute >= evening(double(b))) || (was < morning(double(b)) && minute >= morning(double(b)))) { renew(); break; }
    static uint64_t lastTrips = 0; // JOY trek
    if (seconds < st.next && st.looked && lastTrips == trek::chapters.load()) return;
    const bool changed = lastTrips != trek::chapters.load();
    lastTrips = trek::chapters.load();
    st.next = seconds + 2;
    if (!st.looked || seconds > st.steam_at) { st.steam_at = seconds + 20; st.steam = ask_steam(); }
    const GameBook b = read_book();
    if (b.there && st.slots < 0) {
        st.slots = read_slots(b.bits, st.slot) ? 1 : 0;
        uint8_t at[3];
        newest_of(st.slots == 1 ? st.slot : nullptr, at);
        if (st.play.load() == ~0u) for (int g = 0; g < 3; ++g) st.at[g] = at[g];
        log("fame: the saved games %s: the newest of I in level %d, II %d, III %d", st.slots == 1 ? "looked at" : "not to be read", at[0], at[1], at[2]);
    }
    uint32_t some = 0;
    const uint32_t mine = b.there ? from_bits(b.bits, b.whole, &some, st.slots == 1 ? st.slot : nullptr) : 0;
    const uint32_t native = st.play.load() != ~0u ? st.play.load() & (bit(Before) - 1) : told_whole(mine | st.steam.chapters);
    const uint32_t bits = told_whole(trek::resolve(native));
    if (st.play.load() == ~0u) st.begun = some;
    st.small_ = st.steam.small_;
    const bool first = !st.looked;
    st.looked = true;
    if (first || b.bits[0] != st.book.bits[0] || b.bits[1] != st.book.bits[1] || b.bits[2] != st.book.bits[2])
        log("fame: the game's book %s: I %X II %X III %X, whole %u %u %u; achievements %s: %X, small %X; finished %X, under way %X", b.there ? "read" : "not there", b.bits[0], b.bits[1], b.bits[2], b.whole[0], b.whole[1], b.whole[2],
            st.steam.answers ? "answer" : "do not answer", st.steam.chapters, st.steam.small_, bits, some & ~bits);
    if (st.play.load() == ~0u && b.there) { uint8_t at[3]; for (int g = 0; g < 3; ++g) at[g] = st.at[g]; levels(b.bits, bits, at, st.slots == 1); }
    st.book = b;
    if (first || changed || native != st.truth.load()) { st.truth = native; if (st.play.load() == ~0u) remember(bits); renew(); }
}
void rehearse(uint32_t bits, int set) {
    st.play = bits; st.play_setting = set; st.begun = 0; st.slots = -1;
    for (auto& a : st.at) a = uint8_t(0);
    if (bits != ~0u) { st.truth = bits & (bit(Before) - 1); for (auto& b : st.broke) b = -1; }
    st.next = 0; st.looked = bits != ~0u;
    renew();
}
void rehearse_book(uint32_t one, uint32_t two, uint32_t three, const Slot* slots) {
    const uint32_t b[3] = {one, two, three}, w[3] = {};
    uint32_t some = 0;
    const uint32_t done = from_bits(b, w, &some, slots);
    rehearse(done, ByProgress);
    st.begun = some;
    uint8_t at[3];
    newest_of(slots, at);
    for (int g = 0; g < 3; ++g) st.at[g] = at[g];
}
void rehearse_news(int chapter, double minute) { if (chapter >= 0 && chapter < Before) { if (st.play.load() != ~0u) { st.play = st.play.load() | bit(Chapter(chapter)); st.truth = st.play.load() & (bit(Before) - 1); } st.broke[chapter] = int64_t(minute); st.minute = minute; renew(); } }
std::string story() {
    char t[400];
    int n = snprintf(t, sizeof t, "step %d, setting %d, finished %X, under way %X, told %X, people %zu, names from %d, faces from %d, meetings %.2f (credit %.2f of %.2f), signed %d, changes %d:", step(), setting(), finished(), under_way(), st.told.load(), g_who.size(),
        g_name_at, g_face_at, meetings(), st.credit, st.due, st.signed_n, changes());
    for (int c = 0; c < Chapters; ++c) if (finished(Chapter(c)) && n < 370) n += snprintf(t + n, sizeof t - size_t(n), " %s", kChapter[c].name);
    return t;
}
} }
