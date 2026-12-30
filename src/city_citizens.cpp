// See city_citizens.h.
#define CITY_RELATIONS_TABLES
#include "city_citizens.h"
#include "city_front.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cwchar>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace trmod { namespace citizens {
namespace {
constexpr int kBlockOf = 256, kStages = 3, kTexts = Says + 1 + kStages;      // the dates stand between
constexpr int kMonth[] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
constexpr int kFirst = kMonth[2] + 28;                      // 29 March
constexpr const char* kLooks[] = {"man", "youngman", "woman", "youngwoman", "oldman", "oldwoman", "teenboy", "teengirl", "boy", "girl",
                                  "schoolboy", "schoolgirl", "officeman", "officewoman", "docker", "builder", "police", "policewoman",
                                  "warden", "wardenwoman"};
enum Common { Way, WayNot, WayHere, Other, Bye, Thanks, LaraNew, Commons };

std::wstring widen(const char* s) {
    const int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
    std::wstring out(size_t((std::max)(n - 1, 0)), L'\0');
    if (n > 1) MultiByteToWideChar(CP_UTF8, 0, s, -1, &out[0], n);
    return out;
}
// cabinet.dll, asked for when somebody first speaks: Windows 8 and later have it.
bool unpack(const uint8_t* from, uint32_t size, std::vector<char>& to) {
    using Create = BOOL(WINAPI*)(DWORD, void*, void**);
    using Open = BOOL(WINAPI*)(void*, const void*, size_t, void*, size_t, size_t*);
    using Close = BOOL(WINAPI*)(void*);
    static const HMODULE dll = LoadLibraryExW(L"cabinet.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!dll) return false;
    static const auto create = reinterpret_cast<Create>(reinterpret_cast<void*>(GetProcAddress(dll, "CreateDecompressor")));
    static const auto open = reinterpret_cast<Open>(reinterpret_cast<void*>(GetProcAddress(dll, "Decompress")));
    static const auto close = reinterpret_cast<Close>(reinterpret_cast<void*>(GetProcAddress(dll, "CloseDecompressor")));
    if (!create || !open || !close) return false;
    void* h = nullptr;
    if (!create(5, nullptr, &h)) return false;              // LZMS
    size_t got = 0;
    const bool ok = open(h, from, size, to.data(), to.size(), &got) && got == to.size();
    close(h);
    return ok;
}
bool holds(const std::wstring& q, const wchar_t* list) {    // words parted by |
    for (const wchar_t* a = list; *a;) {
        const wchar_t* b = wcschr(a, L'|');
        const size_t n = b ? size_t(b - a) : wcslen(a);
        if (q.find(std::wstring(a, n)) != std::wstring::npos) return true;
        a += n + (b ? 1 : 0);
    }
    return false;
}
std::wstring lower(const wchar_t* s) {
    std::wstring q(s);
    for (wchar_t& c : q) if (c >= L'A' && c <= L'Z') c = wchar_t(c + 32);
    return q;
}
void replace(std::wstring& s, const wchar_t* what, const std::wstring& with) {
    const size_t n = wcslen(what);
    for (size_t i = 0; (i = s.find(what, i)) != std::wstring::npos; i += with.size()) s.replace(i, n, with);
}
int final_of(const std::wstring& s) {                       // the closing consonant: 0 none, 8 l
    for (size_t i = s.size(); i--;) {
        const wchar_t c = s[i];
        if (c >= 0xAC00 && c <= 0xD7A3) return (c - 0xAC00) % 28;
        if (c >= L'0' && c <= L'9') { static const int d[] = {21, 8, 0, 16, 0, 0, 1, 8, 8, 0}; return d[c - L'0']; }
    }
    return 0;
}
// [eun] and the rest after a name: the pairs the few sentences below use.
void particles(std::wstring& s) {
    static const struct { const wchar_t *mark, *shut, *open; } kPairs[] = {
        {L"[\uc740]", L"\uc740", L"\ub294"}, {L"[\uc774]", L"\uc774", L"\uac00"}, {L"[\uc744]", L"\uc744", L"\ub97c"},
        {L"[\uc73c\ub85c]", L"\uc73c\ub85c", L"\ub85c"}, {L"[\uc774\uc694]", L"\uc774\uc694", L"\uc694"},
        {L"[\uc774\uc5d0\uc694]", L"\uc774\uc5d0\uc694", L"\uc608\uc694"}};
    for (const auto& p : kPairs)
        for (size_t i; (i = s.find(p.mark)) != std::wstring::npos;) {
            const int f = final_of(s.substr(0, i));
            const bool open = !f || (f == 8 && p.open[0] == 0xb85c);
            s.replace(i, wcslen(p.mark), open ? p.open : p.shut);
        }
}
}

#pragma pack(push, 1)
struct Citizens::Who {
    uint32_t name, first;
    uint8_t many[8];
    uint16_t home;
    uint8_t age, flags, own, work, pace, talk;
};
struct With_ { uint32_t line; uint16_t who[4]; };
struct Day { uint16_t from, to; uint32_t text; };
#pragma pack(pop)

int day_of_year(int days) { return ((kFirst + days) % 365 + 365) % 365; }
int day_plan(int days) {
    const int y = day_of_year(days), week = (y + 2) % 7;    // 1 January 1997 is a Wednesday; when the year is over it is 1997 again
    static const int bank[] = {0, 86, 89, 124, 145, 236, 358, 359};
    for (int b : bank) if (y == b) return 6;
    static const int away[][2] = {{0, 5}, {47, 51}, {85, 100}, {145, 149}, {204, 244}, {299, 303}, {353, 364}};
    if (week < 5) for (const auto& a : away) if (y >= a[0] && y <= a[1]) return 7;
    return week;
}

uint32_t place_mark(const Place* p, int n) {
    uint32_t h = 2166136261u;
    for (int i = 0; i < n; ++i)
        for (uint32_t v : {uint32_t(int32_t(p[i].x)), uint32_t(int32_t(p[i].z)), p[i].kind}) h = (h ^ v) * 16777619u;
    return h;
}

bool Citizens::load(const wchar_t* path) {
    static_assert(sizeof(Who) == 24 && sizeof(With_) == 12 && sizeof(Day) == 8, "dat.py writes these");
    unload();
    FILE* f = nullptr;
    if (_wfopen_s(&f, path, L"rb") || !f) return false;
    fseek(f, 0, SEEK_END);
    const long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    char magic[4] = {};
    uint32_t h[4] = {};                                     // version, mark, packed, unpacked
    const long kHead = long(sizeof magic + sizeof h);
    std::vector<uint8_t> packed;
    bool ok = size > kHead && size < 64 << 20 && fread(magic, 1, 4, f) == 4 && fread(h, sizeof h, 1, f) == 1 &&
              !std::memcmp(magic, "KMC6", 4) && h[0] == 6 && h[2] <= uint32_t(size - kHead) && h[3] > 16 && h[3] < 64u << 20;
    if (ok) {
        packed.resize(h[2]);
        blocks_raw_.resize(size_t(size - kHead) - h[2]);
        raw_.resize(h[3]);
        ok = fread(packed.data(), 1, packed.size(), f) == packed.size() &&
             fread(blocks_raw_.data(), 1, blocks_raw_.size(), f) == blocks_raw_.size() && unpack(packed.data(), h[2], raw_) && !raw_.back();
    }
    fclose(f);
    if (!ok) { unload(); return false; }
    // The list of the tables: a tag, where, how many rows. What is not known here is passed over.
    const char* p = raw_.data();
    uint32_t tables = 0;
    std::memcpy(&tables, p, 4);
    const auto table = [&](const char* tag, size_t row, uint32_t& many, uint32_t least = 0) -> const char* {
        many = 0;
        for (uint32_t i = 0; i < tables && 16 + size_t(i) * 12 <= raw_.size(); ++i) {
            uint32_t at = 0, n = 0;
            std::memcpy(&at, p + 8 + i * 12, 4);
            std::memcpy(&n, p + 12 + i * 12, 4);
            if (std::memcmp(p + 4 + i * 12, tag, 4)) continue;
            if (at % 4 || uint64_t(at) + uint64_t(n) * row > raw_.size()) break;
            many = n;
            if (n >= least) return p + at;
            break;
        }
        ok = false;
        return nullptr;
    };
    uint32_t n = 0, places = 0, days = 0, aliases = 0, some = 0;
    who_ = reinterpret_cast<const Who*>(table("WHO ", sizeof(Who), n, 1));
    line_ = reinterpret_cast<const uint16_t*>(table("LINE", 4, lines_, 1));
    with_ = reinterpret_cast<const uint8_t*>(table("WITH", sizeof(With_), withs_));
    place_ = reinterpret_cast<const uint32_t*>(table("PLCE", 8, places, 1));
    day_ = reinterpret_cast<const uint8_t*>(table("DAYS", sizeof(Day), days));
    common_ = reinterpret_cast<const uint32_t*>(table("COMM", 4, some, Commons * 3));
    index_ = reinterpret_cast<const uint32_t*>(table("INDX", 8, blocks_, 2));
    alias_ = reinterpret_cast<const uint32_t*>(table("ALIA", 8, aliases));
    name_ = table("NAME", 1, names_, 2);
    life_ = reinterpret_cast<const uint8_t*>(table("LIFE", 40, some, n));
    body_ = reinterpret_cast<const uint8_t*>(table("BODY", 6, some, n));
    temper_ = reinterpret_cast<const uint8_t*>(table("TEMP", 10, some, n));
    uint32_t rels = 0, matters = 0;
    rel_at_ = reinterpret_cast<const uint32_t*>(table("RELX", 4, some, n + 1));
    const char* rel = table("RELS", 8, rels);
    rel_ = reinterpret_cast<const uint64_t*>(rel);
    mate_ = reinterpret_cast<const uint8_t*>(table("MATE", 4, mates_));
    until_ = reinterpret_cast<const uint8_t*>(table("UNTL", 4, untils_));
    reach_ = reinterpret_cast<const uint8_t*>(table("RECH", 12, some, n));
    kin_word_ = reinterpret_cast<const uint32_t*>(table("KINW", 4, kin_words_));
    civil_ = reinterpret_cast<const uint8_t*>(table("CIVI", 1, some, n));
    firm_ = reinterpret_cast<const uint16_t*>(table("FIRM", 2, some, n));
    role_ = reinterpret_cast<const uint16_t*>(table("ROLE", 6, some, mates_));
    matter_at_ = reinterpret_cast<const uint32_t*>(table("MATX", 4, some, n + 1));
    matter_ = reinterpret_cast<const uint8_t*>(table("MATR", 18, matters));
    lever_ = reinterpret_cast<const uint8_t*>(table("LEVR", 16, levers_));
    kind_ = reinterpret_cast<const uint32_t*>(table("KIND", 4, kinds_));
    end_ = reinterpret_cast<const uint32_t*>(table("ENDS", 4, ends_));
    const bool good = ok;                                   // files from before there were any
    post_ = reinterpret_cast<const uint8_t*>(table("POST", 1, some, n));
    diary_ = reinterpret_cast<const uint8_t*>(table("DIRY", 1, some, 365));
    bases_ = reinterpret_cast<const uint8_t*>(table("SPBS", 1, nbases_));
    special_ = reinterpret_cast<const uint32_t*>(table("SPCL", 8, specials_));
    if (!bases_ || !special_) nbases_ = specials_ = 0;
    pitch_ = reinterpret_cast<const uint16_t*>(table("PTCH", 4, pitches_));
    if (!pitch_) pitches_ = 0;
    way_ = reinterpret_cast<const uint32_t*>(table("TALK", 4, some, n));
    ok = good;
    if (ok) --blocks_;                                      // the last row is the end
    if (!ok || n > 0xFFFF || places > 0xFFFF || blocks_ != (n + kBlockOf - 1) / kBlockOf || rel_at_[n] > rels || (reinterpret_cast<uintptr_t>(rel) & 7) || matter_at_[n] > matters) {
        unload();
        return false;
    }
    block_ = blocks_raw_.data();
    places_ = int(places);
    days_ = int(days);
    aliases_ = int(aliases);
    mark_ = h[1];
    n_ = int(n);
    return true;
}
void Citizens::unload() {
    raw_.clear();
    raw_.shrink_to_fit();
    blocks_raw_.clear();
    blocks_raw_.shrink_to_fit();
    open_.clear();
    forget();
    begin_.clear();
    which_ = -1;
    n_ = places_ = days_ = aliases_ = 0;
    lines_ = withs_ = names_ = blocks_ = 0;
    post_ = diary_ = bases_ = nullptr;
    special_ = nullptr;
    specials_ = nbases_ = pitches_ = 0;
    pitch_ = nullptr;
}
const Citizens::Who* Citizens::who(uint32_t c) const { return c < uint32_t(n_) ? who_ + c : nullptr; }

// ------------------------------------------------------------------------------------------------ the timetable
int Citizens::plan(int days) const { return diary_ ? diary_[day_of_year(days)] : day_plan(days); }
int Citizens::base(int plan) const {
    plan &= kFoul - 1;
    return plan < 8 ? plan : plan < 8 + int(nbases_) ? bases_[plan - 8] : 0;
}
// Where a day of his begins in the lines, and how many it has: his own for a day like no other, if it changes anything for him.
bool Citizens::span(uint32_t c, int plan, uint32_t& at, int& many) const {
    const Who* w = who(c);
    if (!w || plan < 0) return false;
    plan &= kFoul - 1;
    if (plan > 7) {
        const uint32_t key = uint32_t(plan) << 16 | c;
        uint32_t lo = 0, hi = specials_;
        while (lo < hi) { const uint32_t mid = (lo + hi) / 2; if (special_[mid * 2] < key) lo = mid + 1; else hi = mid; }
        if (lo < specials_ && special_[lo * 2] == key) { at = special_[lo * 2 + 1] & 0xFFFFFF; many = int(special_[lo * 2 + 1] >> 24); return at + uint32_t(many) <= lines_; }
        plan = base(plan);
    }
    if (plan > 7) return false;
    at = w->first;
    for (int d = 0; d < plan; ++d) at += w->many[d];
    many = w->many[plan];
    return at + uint32_t(many) <= lines_;
}
// Whether whoever leads there gives up a bench in the rain; half: of the minute he would set out. sheets.py, wet().
static bool gives_up(uint32_t k, uint32_t half) {
    uint32_t x = k * 2654435761u ^ (half * 40503u + 7) * 2246822519u;
    x = (x ^ x >> 15) * 2246822519u;
    return ((x ^ x >> 13) >> 8 & 255) < 218;
}
int Citizens::day(uint32_t c, int plan, walkers::Line* out, int room) const {
    if (const int count = front::outing(this,c,plan,out,room); count >= 0) return count;
    uint32_t at = 0;
    int n = 0;
    if (!span(c, plan, at, n)) return 0;
    n = (std::min)(n, room);
    for (int i = 0; i < n; ++i) {
        const uint16_t word = line_[(at + i) * 2], what = line_[(at + i) * 2 + 1];
        walkers::Line& o = out[i];
        o = walkers::Line();
        o.from = float((word & 1023) * 2) / 60;
        o.purpose = uint8_t(word >> 10 & 15);
        o.inside = (word >> 15) != 0;
        if (word >> 14 & 1) {                               // where he goes stands with the one who takes him
            o.lead = what;
            const Who* l = who(what);
            if (!l) return i;
            uint32_t b = 0;
            int his = 0;
            o.place = l->home;
            if (!span(what, plan, b, his)) his = 0;
            for (int k = 0; k < his; ++k)
                if ((line_[(b + k) * 2] & 1023) == (word & 1023) && !(line_[(b + k) * 2] >> 14 & 1)) o.place = line_[(b + k) * 2 + 1];
        } else o.place = what;
        if (o.place >= places_) o.place = 0;
    }
    // Who goes along with whom: a short table, in order.
    const With_* t = reinterpret_cast<const With_*>(with_);
    const With_* e = t + withs_;
    for (const With_* q = std::lower_bound(t, e, at, [](const With_& a, uint32_t b) { return a.line < b; });
         q < e && q->line < at + uint32_t(n); ++q) {
        walkers::Line& o = out[q->line - at];
        for (uint16_t k : q->who) if (k < n_ && o.many < 4) o.with[o.many++] = k;
    }
    if (!(plan & kFoul)) return n;
    int m = 0;                                              // it rains cats and dogs: whatever there was to sit on stays empty, and from home he does not go home
    for (int i = 0; i < n; ++i) {
        const walkers::Line& o = out[i];
        int k = m;
        while (k && out[k - 1].purpose == walkers::ToStation) --k;
        if (o.purpose == walkers::ToRest && !o.inside && gives_up(o.lead >= 0 ? uint32_t(o.lead) : c, line_[(at + i) * 2] & 1023)) { m = k; continue; }  // nor does anybody take the bus to it
        if (k && (o.purpose == walkers::AtHome || o.purpose == walkers::ToHome) && out[k - 1].place == o.place && (k < m || (!o.many && o.lead < 0))) { m = k; continue; }
        if (m != i) out[m] = out[i];
        ++m;
    }
    return m;
}

// ------------------------------------------------------------------------------------------------ for the minds
DayLife Citizens::life(uint32_t c, int plan) const {
    DayLife o;
    if (c >= uint32_t(n_) || plan < 0) return o;
    plan = base(plan);
    const uint8_t* b = life_ + size_t(c) * 40 + size_t(plan) * 5;
    const auto t = [](uint8_t v) { return v == 255 ? -1 : 240 + v * 10; };
    o.wake = t(b[0]); o.sleep = t(b[1]); o.breakfast = t(b[2]); o.dinner = t(b[3]); o.tea = t(b[4]);
    return o;
}
Body Citizens::body(uint32_t c) const {
    Body o;
    if (c >= uint32_t(n_)) return o;
    const uint8_t* b = body_ + size_t(c) * 6;
    o.pay = b[0]; o.payday = b[1]; o.purse = b[2]; o.strain = b[3] & 3; o.dull = b[3] >> 2 & 3;
    o.limits = uint16_t(b[4] | b[5] << 8);
    return o;
}
const uint64_t* Citizens::facts(uint32_t c, int& n) const {
    n = 0;
    if (c >= uint32_t(n_)) return nullptr;
    n = int(rel_at_[c + 1] - rel_at_[c]);
    return rel_ + rel_at_[c];
}
const uint64_t* Citizens::between(uint32_t a, uint32_t b, int& n) const {
    int all = 0;
    const uint64_t *p = facts(a, all), *e = p + all;
    const uint64_t *lo = std::lower_bound(p, e, uint64_t(b) << 50), *hi = lo;
    while (hi < e && *hi >> 50 == b) ++hi;
    n = int(hi - lo);
    return lo;
}
bool Citizens::holds(uint64_t v, int day) const {
    const Fact f = fact(v);
    if (f.why != CauseMatter || f.cause >= mates_) return true;
    const uint8_t* m = mate_ + size_t(f.cause) * 4;
    const int turn = m[2] | m[3] << 8, back = kRelations[f.rel].inverse;
    for (uint32_t i = 0; i < untils_; ++i) {
        const uint8_t* u = until_ + size_t(i) * 4;
        if (u[0] == m[0] && u[3] == m[1] && (u[1] == f.rel || u[1] == back) && (u[2] ? day < turn : day >= turn)) return false;
    }
    return true;
}
namespace {
// He would call him a friend: warm enough, and not of the family. relations.py friend().
constexpr int kFriendly = 45;
bool friendly(const uint64_t* p, int n) {
    return n && kRelations[fact(*p).rel].family != FKin && kRelations[fact(*p).rel].family != FMatters && kRelations[fact(*p).rel].family != FFollows &&
           fact(*p).warmth >= kFriendly;
}
double within(double v, double lo) { return v < lo ? lo : v > 100 ? 100 : std::nearbyint(v); }
}
bool Citizens::has(uint32_t a, uint32_t b, uint8_t rel, int day) const {
    uint64_t p[24];
    const int n = rows(a, b, p, 24);
    if (rel == RFriendOf && friendly(p, n)) return true;
    for (int i = 0; i < n; ++i) if (fact(p[i]).rel == rel) return holds(p[i], day);
    return false;
}
Stance Citizens::stance(uint32_t a, uint32_t b, int day) const {
    uint64_t p[24];
    const int n = rows(a, b, p, 24);
    double v[GCount] = {0, 0, 0, -4, 0, 16, 8, 0};
    Stance o;
    if (a >= uint32_t(n_)) return o;
    int base = -1;
    for (int i = 0; i < n && base < 0; ++i) {
        const uint8_t family = kRelations[fact(p[i]).rel].family;
        if (family != FMatters && family != FFollows) base = fact(p[i]).rel;
    }
    if (friendly(p, n) && base > RFriendOf) base = RFriendOf;
    int lo = -40, hi = 70;                                  // as far as anybody goes without a reason
    if (base >= 0) {
        for (int k = 0; k < GCount; ++k) v[k] = kRelations[base].feel[k];
        v[GWarmth] = fact(*p).warmth;
        for (int i = 0; i < n; ++i) if (fact(p[i]).rel == base && fact(p[i]).why != CauseGiven) { lo = -100; hi = 100; }
    }
    for (int i = 0; i < n; ++i) {
        const RelRow& r = kRelations[fact(p[i]).rel];
        if ((r.family != FMatters && r.family != FFollows) || !holds(p[i], day)) continue;
        for (int k = 0; k < GCount; ++k) v[k] += r.feel[k];
        lo = -100; hi = 100;
    }
    const uint8_t* t = temper(a);                           // relations.py temper(): cou 1, neat 5, tru 7, pri 8, wor 9
    const double cou = t[1] - 50, neat = t[5] - 50, tru = t[7] - 50, pri = t[8] - 50, wor = t[9] - 50;
    const double w[GCount] = {within(v[0], -100), within(v[1] * (1 - .006 * pri), 0), within(v[2] * (1 + .016 * pri), 0), within(v[3] + .35 * tru, -100),
                              within(v[4] * (1 - .013 * cou), 0), within(v[5] + .22 * -tru + .1 * wor, 0), within(v[6] * (1 + .004 * neat), 0),
                              within(v[7] * (1 + .005 * wor), 0)};
    for (int k = 0; k < GCount; ++k) o.g[k] = int8_t((std::max)(lo, (std::min)(hi, int(w[k]))));
    return o;
}
const char* Citizens::kin_word(const Fact& f) const { return f.word < kin_words_ ? text(kin_word_[f.word]) : ""; }

// ------------------------------------------------------------------------------------------------ what changes in play
int Citizens::rows(uint32_t a, uint32_t b, uint64_t* out, int room) const {
    int n = 0, some = 0;
    const uint64_t* p = between(a, b, some);
    for (int i = 0; i < some && n < room; ++i) if (struck_.empty() || !struck(a, p[i])) out[n++] = p[i];
    if (!added_.empty()) {
        const int was = n;
        for (auto q = std::lower_bound(added_.begin(), added_.end(), Row{a, uint64_t(b) << 50}); q != added_.end() && q->who == a && q->fact >> 50 == b && n < room; ++q) out[n++] = q->fact;
        if (was && n > was) std::inplace_merge(out, out + was, out + n);
    }
    return n;
}
bool Citizens::struck(uint32_t a, uint64_t f) const { return std::binary_search(struck_.begin(), struck_.end(), Row{a, f}); }
int Citizens::later(uint32_t a, uint64_t* out, int room) const {
    int n = 0;
    for (auto q = std::lower_bound(added_.begin(), added_.end(), Row{a, 0}); q != added_.end() && q->who == a && n < room; ++q) out[n++] = q->fact;
    return n;
}
template <class F> void Citizens::each(uint32_t a, F&& f) const {
    int n = 0;
    const uint64_t* p = facts(a, n);
    for (int i = 0; i < n; ++i) if (struck_.empty() || !struck(a, p[i])) f(fact(p[i]));
    for (auto q = std::lower_bound(added_.begin(), added_.end(), Row{a, 0}); q != added_.end() && q->who == a; ++q) f(fact(q->fact));
}
// A fact and its inverse, unless it is there. Warmth as the two have it, else none.
void Citizens::add(uint32_t a, uint8_t rel, uint32_t b, uint8_t why, int cause, std::vector<Change>* what) {
    if (a == b || a >= uint32_t(n_) || b >= uint32_t(n_)) return;
    uint64_t p[24];
    for (int side = 0; side < 2; ++side) {
        const int n = rows(a, b, p, 24);
        bool there = false;
        for (int i = 0; i < n; ++i) there = there || fact(p[i]).rel == rel;
        if (!there) {
            const uint64_t f = uint64_t(b) << 50 | uint64_t(rel) << 42 | uint64_t((n ? fact(*p).warmth : 0) + 100) << 34 | uint64_t(kRelations[rel].knows) << 25 |
                               uint64_t(why) << 23 | uint64_t(cause < 0 ? 0 : cause) << 9;
            const Row r{a, f};
            added_.insert(std::lower_bound(added_.begin(), added_.end(), r), r);
            if (what) what->push_back({a, f, false});
        }
        std::swap(a, b);
        rel = kRelations[rel].inverse;
    }
}
// The rest of a rule's conditions from the i-th on, v: a, b, x or ~0; every a, b that meets them goes into found.
bool Citizens::meets(int rule, size_t i, uint32_t v[3], uint32_t* found, int& n, int room) const {
    constexpr size_t kAll = sizeof kWhen / sizeof *kWhen;
    while (i < kAll && kWhen[i].rule < rule) ++i;
    if (i >= kAll || kWhen[i].rule != rule) {
        if (v[0] == ~0u || v[1] == ~0u) return false;
        for (int k = 0; k < n; ++k) if (found[k * 2] == v[0] && found[k * 2 + 1] == v[1]) return true;
        if (n < room) { found[n * 2] = v[0]; found[n * 2 + 1] = v[1]; ++n; }
        return true;
    }
    const When& w = kWhen[i];
    const uint32_t u = v[w.u], o = v[w.v];
    if (w.what >= 240) {
        if (u == ~0u || o == ~0u) return false;
        bool is = false;
        uint64_t p[24];
        if (w.what == 240) is = firm_[u] && firm_[u] == firm_[o];
        else if (w.what == 241) is = who(u)->age > 17;
        else if (w.what == 242) is = who(u)->age < 18;
        else for (int k = 0, m = rows(u, o, p, 24); k < m; ++k) is = is || (kRelations[fact(p[k]).rel].family != FMatters && kRelations[fact(p[k]).rel].family != FFollows);
        return is == (w.yes != 0) && meets(rule, i + 1, v, found, n, room);
    }
    const auto kind = [&](const Fact& f) { return !w.kind || (f.why == CauseMatter && f.cause < mates_ && !std::strcmp(kind_name(mate_[size_t(f.cause) * 4]), w.kind)); };
    bool any = false;
    if (u != ~0u && o != ~0u) {
        bool is = w.what == RFriendOf && has(u, o, RFriendOf, 0);
        uint64_t p[24];
        for (int k = 0, m = rows(u, o, p, 24); k < m; ++k) is = is || (fact(p[k]).rel == w.what && kind(fact(p[k])));
        return is == (w.yes != 0) && meets(rule, i + 1, v, found, n, room);
    }
    const bool on = u != ~0u;                               // from the one there is to all the others
    const uint32_t from = on ? u : o;
    if (from == ~0u) return false;
    const uint8_t rel = on ? w.what : kRelations[w.what].inverse, open = on ? w.v : w.u;
    uint32_t last = ~0u;
    each(from, [&](const Fact& f) {
        const bool friends = w.what == RFriendOf && f.to != last && has(on ? from : f.to, on ? f.to : from, RFriendOf, 0);
        last = f.to;
        if (!friends && (f.rel != rel || !kind(f))) return;
        if (f.to == v[0] || f.to == v[1] || f.to == v[2]) return;
        uint32_t t[3] = {v[0], v[1], v[2]};
        t[open] = f.to;
        any = meets(rule, i + 1, t, found, n, room) || any;
    });
    return any;
}
// What the rules make of a new fact 'u rel v': wherever it can stand in one of them, the rest is looked for round the two.
void Citizens::follow(uint32_t u, uint8_t rel, uint32_t v, std::vector<Change>* what) {
    for (const When& w : kWhen) {
        const bool here = w.yes && w.what == rel, back = w.yes && w.what < 240 && kRelations[w.what].inverse == rel;
        if (!here && !back) continue;
        uint32_t t[3] = {~0u, ~0u, ~0u}, found[128];
        t[w.u] = here ? u : v;
        t[w.v] = here ? v : u;
        int n = 0;
        meets(w.rule, 0, t, found, n, 64);
        for (int i = 0; i < n; ++i) add(found[i * 2], kRules[w.rule].to, found[i * 2 + 1], CauseRule, w.rule, what);
    }
}
bool Citizens::tell(uint32_t b, uint32_t a, int matter, int day, std::vector<Change>* what) {
    uint64_t p[24];
    int hidden = -1;
    const int n = rows(a, b, p, 24);
    for (int i = 0; i < n && hidden < 0; ++i) {
        const Fact f = fact(p[i]);
        if (f.rel == RHidesFrom && (matter < 0 || (f.why == CauseMatter && f.cause == matter))) hidden = i;
    }
    if (hidden < 0 || told_.size() >= 4096) return false;
    const Fact f = fact(p[hidden]);
    const auto strike = [&](uint32_t who, uint64_t row) {
        const auto in = std::lower_bound(added_.begin(), added_.end(), Row{who, row});
        if (in != added_.end() && in->who == who && in->fact == row) added_.erase(in);
        else { const Row r{who, row}; struck_.insert(std::lower_bound(struck_.begin(), struck_.end(), r), r); }
        if (what) what->push_back({who, row, true});
    };
    strike(a, p[hidden]);
    for (int i = 0, m = rows(b, a, p, 24); i < m; ++i) if (fact(p[i]).rel == RIsKeptInTheDarkBy) strike(b, p[i]);
    std::vector<uint32_t> keep;                             // whoever kept it with him need not look away any more
    each(a, [&](const Fact& k) { if (k.rel == RConfidesIn) keep.push_back(k.to); });
    for (uint32_t k : keep) for (int i = 0, m = rows(k, b, p, 24); i < m; ++i) if (fact(p[i]).rel == RKnowsWhatIsKeptFrom) strike(k, p[i]);
    const int cause = f.why == CauseMatter ? f.cause : -1;
    const uint8_t why = cause < 0 ? uint8_t(CauseGiven) : uint8_t(CauseMatter);
    add(b, RKnowsTroubleOf, a, why, cause, what);
    const char* kind = cause >= 0 && uint32_t(cause) < mates_ ? kind_name(mate_[size_t(cause) * 4]) : "*";
    bool known = false;
    for (const Out& o : kOut) known = known || !std::strcmp(o.kind, kind);
    for (const Out& o : kOut) {
        if (std::strcmp(o.kind, known ? kind : "*")) continue;
        const auto person = [&](uint8_t r) { return r == 3 ? a : r == 4 ? b : cause >= 0 && role_[size_t(cause) * 3 + r] != 0xFFFF ? uint32_t(role_[size_t(cause) * 3 + r]) : ~0u; };
        const uint32_t x = person(o.who), y = person(o.whom);
        if (x == ~0u || y == ~0u || x == y) continue;
        const size_t before = added_.size();
        add(x, o.rel, y, why, cause, what);
        if (added_.size() > before) follow(x, o.rel, y, what);
    }
    told_.push_back(Said{uint16_t(b), uint16_t(a), int16_t(matter), uint16_t(day)});
    return true;
}
std::vector<uint8_t> Citizens::save() const {
    std::vector<uint8_t> o(8 + told_.size() * sizeof(Said));
    const uint32_t head[2] = {mark_ ^ uint32_t(n_) * 2654435761u, uint32_t(told_.size())};
    std::memcpy(o.data(), head, 8);
    if (!told_.empty()) std::memcpy(o.data() + 8, told_.data(), told_.size() * sizeof(Said));
    return o;
}
bool Citizens::load_told(const uint8_t* b, size_t n) {
    uint32_t head[2] = {};
    if (n < 8 || !n_) return false;
    std::memcpy(head, b, 8);
    if (head[0] != (mark_ ^ uint32_t(n_) * 2654435761u) || head[1] > 4096 || n < 8 + size_t(head[1]) * 8) return false;
    forget();
    for (uint32_t i = 0; i < head[1]; ++i) {
        Said t;
        std::memcpy(&t, b + 8 + i * sizeof t, sizeof t);
        tell(t.b, t.a, t.matter, t.day);
    }
    return true;
}

// The famous: figures.py, the same sums.
bool Citizens::fan(uint32_t c, uint8_t figure) const {
    uint32_t mask = 0;
    if (c < uint32_t(n_)) std::memcpy(&mask, reach_ + size_t(c) * 12 + 8, 4);
    return figure < FigCount && (mask >> figure & 1);
}
namespace {
double exposure(const uint8_t* reach, uint8_t figure, int day) {
    double miss = 1;
    for (int i = 0; i < RoadCount; ++i) {
        double there = 0;
        for (const Shown& s : kShown) if (s.figure == figure && s.road == i && day >= s.day) there += s.more;
        there = (std::min)(1., (std::max)(0., kFigures[figure].seen[i] + there));
        miss *= 1 - reach[i] / 200. * there;
    }
    return 1 - miss;
}
double part(double v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
}
float Citizens::knows_of(uint32_t c, uint8_t figure, int day) const {
    return c < uint32_t(n_) && figure < FigCount ? float(exposure(reach_ + size_t(c) * 12, figure, day)) : 0.f;
}
Citizens::Reach Citizens::reach(uint32_t c) const {
    Reach o;
    if (c >= uint32_t(n_)) return o;
    const uint8_t* b = reach_ + size_t(c) * 12;
    for (int i = 0; i < RoadCount; ++i) o.road[i] = uint8_t(b[i] / 2);
    o.interest = uint8_t(b[6] / 2);
    o.sort = b[7];
    return o;
}
Stance Citizens::regard(uint32_t c, uint8_t figure, int day, float known) const {
    Stance o;
    if (c >= uint32_t(n_) || figure >= FigCount) return o;
    const uint8_t* t = temper(c);
    const FigureRow& f = kFigures[figure];
    const double e = known >= 0 ? part(double(known)) : exposure(reach_ + size_t(c) * 12, figure, day), his = fan(c, figure) ? 1 : 0, money = body(c).purse;
    const int age = who(c)->age;
    const double a = int64_t(uint64_t(c) * 7919 + figure * 104729ull) % 1000 / 1000. - .5, b = int64_t(uint64_t(c) * 6101 + figure * 65537ull) % 1000 / 1000. - .5;
    const double cou = t[1] - 50., war = t[2] - 50., tru = t[7] - 50., pri = t[8] - 50., wor = t[9] - 50.;
    const double near_ = figure == FigLara ? part(1 - std::abs(age - 29) / 30.) : .3;                  // who is of her age compares himself
    const double adm = 100 * e * part(.33 + .012 * cou + .008 * war - .011 * pri + .12 * (age < 20) + .34 * a + .17 * his) * f.feel[0];
    const double envy = 100 * e * part(.12 + .019 * pri - .010 * war + .06 * (2 - money) + .26 * near_ + .28 * b) * f.feel[1];
    const double warm = 100 * e * part(.24 + .013 * war - .005 * pri + .15 * (age < 16) + .26 * b + .20 * his) * f.feel[2];
    const double trust = 30 * e * part(.5 + .01 * tru), wary = (std::min)(100., (std::max)(0., 14 - .62 * tru + .42 * wor)) * f.feel[3];
    const double v[GCount] = {warm, adm, envy, trust, 0, wary, .5 * adm + 10 * e, 0};
    for (int k = 0; k < GCount; ++k) o.g[k] = int8_t(within((std::min)(v[k], 70.), 0));             // nobody is beside himself over a photograph
    return o;
}
const FigureRow& figure(uint8_t f) { return kFigures[f < FigCount ? f : 0]; }
const RelRow& relation(uint8_t r) { return kRelations[r < RCount ? r : 0]; }
const RuleRow& rule(uint8_t r) { return kRules[r < QCount ? r : 0]; }
const Mixture* mixture(const Stance& s) {
    const auto there = [&](uint8_t g, uint8_t from) { return g == 255 || (g & 16 ? -s.g[g & 15] : s.g[g]) >= from; };
    for (const Mixture& m : kMixtures) if (there(m.a, m.from_a) && there(m.b, m.from_b)) return &m;
    return nullptr;
}
int Citizens::matters(uint32_t c, Matter* out, int room) const {
    if (c >= uint32_t(n_)) return 0;
    const int n = (std::min)(int(matter_at_[c + 1] - matter_at_[c]), room);
    const uint8_t* b = matter_ + size_t(matter_at_[c]) * 18;
    for (int i = 0; i < n; ++i, b += 18) {
        Matter& m = out[i];
        const auto u = [&](int at) { return uint32_t(b[at] | b[at + 1] << 8); };
        m.number = u(0) == 0xFFFF ? -1 : int(u(0));
        m.kind = b[2]; m.role = b[3]; m.ending = b[4]; m.weight = b[5];
        for (int k = 0; k < 3; ++k) m.turns[k] = int16_t(u(6 + k * 2));
        m.due = int16_t(u(12));
        m.other = u(14) == 0xFFFF ? ~0u : u(14);
        m.levers = uint16_t(u(16));
    }
    return n;
}
int Citizens::levers(uint8_t kind, Lever* out, int room) const {
    for (const int want : {int(kind), 255}) {
        int n = 0;
        for (uint32_t i = 0; i < levers_ && n < room; ++i) {
            const uint8_t* b = lever_ + size_t(i) * 16;
            if (b[0] != want) continue;
            Lever& l = out[n++];
            l.kind = kind; l.verb = b[1]; l.trust = b[2]; l.ending = b[3];
            for (int k = 0; k < 8; ++k) l.feel[k] = int8_t(b[4 + k]);
            l.trusts = int8_t(b[12]);
        }
        if (n) return n;
    }
    return 0;
}
const char* Citizens::kind_name(uint8_t k) const { return k < kinds_ ? text(kind_[k]) : ""; }
const char* Citizens::ending_name(uint8_t k) const { return k < ends_ ? text(end_[k]) : ""; }
int Citizens::place_at(uint32_t c, int plan, float hour) const {
    walkers::Line l[32];
    const int n = day(c, plan, l, 32);
    int k = 0;
    while (k + 1 < n && l[k + 1].from <= hour) ++k;
    return n ? l[k].place : -1;
}
int Citizens::company(uint32_t c, int plan, float hour, With* out, int room) const {
    walkers::Line l[32], q[32];
    const int n = day(c, plan, l, 32);
    if (!n) return 0;
    int k = 0, many = 0;
    while (k + 1 < n && l[k + 1].from <= hour) ++k;
    const auto put = [&](uint32_t who, bool walking) {
        if (who == c || many >= room) return;
        for (int i = 0; i < many; ++i) if (out[i].who == who) return;
        int some = 0;
        const uint64_t* f = between(c, who, some);
        out[many].who = who; out[many].walking = walking; out[many++].rel = some ? fact(*f).rel : uint8_t(RCount);
    };
    for (int i = 0; i < l[k].many; ++i) put(l[k].with[i], true);
    if (l[k].lead >= 0) {
        put(uint32_t(l[k].lead), true);
        const int m = day(uint32_t(l[k].lead), plan, q, 32);
        for (int j = 0; j < m; ++j)
            if (std::fabs(q[j].from - l[k].from) < .04f) for (int i = 0; i < q[j].many; ++i) put(q[j].with[i], true);
    }
    int some = 0;
    uint32_t last = ~0u;
    const uint64_t* f = facts(c, some);
    for (int i = 0; i < some; ++i) {
        const uint32_t who = uint32_t(f[i] >> 50);
        if (who != last && place_at(who, plan, hour) == l[k].place) put(who, false);
        last = who;
    }
    return many;
}
float Citizens::pace(uint32_t c) const { const Who* w = who(c); return w ? w->pace * .01f : 1.3f; }
int Citizens::manner(uint32_t c) const { const Who* w = who(c); return w ? (std::min)(w->flags >> 6, 2) : 0; }
int Citizens::home(uint32_t c) const { const Who* w = who(c); return w ? w->home : 0; }
uint8_t Citizens::extra(uint32_t c) const {
    const Who* w = who(c);
    if (!w) return 0;
    return uint8_t((w->flags & 2 ? walkers::Old_ : 0) | (w->flags & 4 ? walkers::Child : 0) | (w->flags & 8 ? walkers::Bag : 0) | (w->flags & 32 ? walkers::Tourist : 0));
}
const char* Citizens::look(uint32_t c, bool at_work) const {
    const Who* w = who(c);
    const int k = w ? (at_work ? w->work : w->own) : 0;
    return kLooks[k < int(sizeof kLooks / sizeof *kLooks) ? k : 0];
}
bool Citizens::woman(uint32_t c) const { const Who* w = who(c); return w && w->flags & 1; }
int Citizens::age(uint32_t c) const { const Who* w = who(c); return w ? w->age : 0; }

// ------------------------------------------------------------------------------------------------ words
std::wstring Citizens::pick(uint32_t at, bool ko) const {
    if (at >= names_) return {};
    const char* s = name_ + at;
    if (ko) {
        const size_t n = strnlen(s, names_ - at);
        if (at + n + 1 >= names_) return {};
        s += n + 1;
    }
    return widen(s);
}
std::wstring Citizens::name(uint32_t c, bool ko) const { const Who* w = who(c); return w ? pick(w->name, ko) : std::wstring(); }
std::wstring Citizens::place(int i, bool ko, bool bare) const {
    if (i >= places_ && this == front::diary.book) return front::where(i,ko);
    return i >= 0 && i < places_ ? pick(place_[i * 2 + (bare ? 1 : 0)], ko) : std::wstring();
}
bool Citizens::prepare(uint32_t c) const {
    if (c >= uint32_t(n_)) return false;
    const int b = int(c) / kBlockOf, people = (std::min)(kBlockOf, n_ - b * kBlockOf);
    if (b != which_) {
        const uint32_t at = index_[b * 2], size = index_[b * 2 + 1];
        uint32_t packed = 0;
        which_ = -1;
        if (uint64_t(at) + 4 > blocks_raw_.size() || !size || size > 8u << 20) return false;
        std::memcpy(&packed, block_ + at, 4);
        if (uint64_t(at) + 4 + packed > blocks_raw_.size()) return false;
        open_.assign(size, 0);
        if (!unpack(block_ + at + 4, packed, open_) || open_.back()) return false;
        begin_.clear();
        for (size_t i = 0; i < open_.size(); i += strlen(&open_[i]) + 1) begin_.push_back(uint32_t(i));
        if (int(begin_.size()) != people * kTexts * 2) return false;
        which_ = b;
    }
    return true;
}
bool Citizens::block(uint32_t c, const char** out, bool ko) const {
    if (!prepare(c)) return false;
    const int people = (std::min)(kBlockOf, n_ - which_ * kBlockOf);
    // Everybody's hello, then everybody's work ...: like beside like packs best.
    for (int k = 0; k < kTexts; ++k) out[k] = &open_[begin_[size_t(((ko ? kTexts : 0) + k) * people + int(c) % kBlockOf)]];
    return true;
}
std::wstring Citizens::say(uint32_t c, Say what, bool ko) const {
    const char* t[kTexts];
    return block(c, t, ko) && what < Says ? widen(t[what]) : std::wstring();
}
std::wstring Citizens::issue(uint32_t c, int days, bool ko) const {
    const char* t[kTexts];
    const int at = stage(c, days, ko);
    return block(c, t, ko) ? widen(t[Says + 1 + at]) : std::wstring();
}
int Citizens::stage(uint32_t c, int days, bool ko) const {
    const char* t[kTexts];
    if (!block(c, t, ko)) return 0;
    const int y = day_of_year(days);
    int at = 0;
    const char* s = t[Says];
    for (int i = 0; i < kStages && *s; ++i) {
        char* e = nullptr;
        if (y >= int(strtol(s, &e, 10)) && *t[Says + 1 + i]) at = i;
        s = e && *e ? e + 1 : "";
    }
    return at;
}
std::wstring Citizens::today(int days, bool ko) const {
    const int y = day_of_year(days);
    const Day* d = reinterpret_cast<const Day*>(day_);
    int best = -1;
    for (int i = 0; i < days_; ++i)
        if (y >= d[i].from && y <= d[i].to && (best < 0 || d[i].to - d[i].from < d[best].to - d[best].from)) best = i;
    return best < 0 ? std::wstring() : pick(d[best].text, ko);
}

Topic topic(const wchar_t* question) {
    const std::wstring q = lower(question);
    static const struct { Topic t; const wchar_t* words; } kAsk[] = {
        {AskThanks, L"thank|cheers|\uace0\ub9c8\uc6cc|\uace0\ub9d9|\uac10\uc0ac"},
        {AskBye, L"bye|good night|see you|\uc798 \uac00|\uc548\ub155\ud788|\uc774\ub9cc|\ub610 \ubd10"},
        {AskTold, L"who told|who said|how do you know|\ub204\uac00 \uadf8|\ub204\uac00 \ub9d0|\ub204\uad6c\ud55c\ud14c|\uc5b4\ub514\uc11c \ub4e4|\uc5b4\ub5bb\uac8c \uc54c"},
        {AskLara, L"remember me|know me|met before|have we met|\uc6b0\ub9ac \ub9cc\ub09c|\ub9cc\ub09c \uc801|who am i|\uc800 \uae30\uc5b5|\ub098 \uae30\uc5b5|\uc800\ub97c \uc544|\uc800 \uc544\uc138|\uc6b0\ub9ac \uc804\uc5d0"},
        {AskTime, L"what time|the time|\uba87 \uc2dc|\uba87\uc2dc"},
        {AskToday, L"what's on|what is on|today|\ubb34\uc2a8 \ub0a0|\ud589\uc0ac|\ucd95\uc81c|\ubcfc\uac70\ub9ac"},
        {AskHelp, L"can i help|do for you|going to do about|\ub3c4\uc640|\ub3c4\uc6b8|\uc5b4\ub5bb\uac8c \ud560|\uc5b4\uca4c"},
        {AskAge, L"how old|your age|\uba87 \uc0b4|\ub098\uc774|\uc5f0\uc138"},
        {AskHome, L"you live|your house|your address|\uc5b4\ub514 \uc0ac|\uc5b4\ub514\uc5d0 \uc0ac|\uc5b4\ub514 \uc0b4|\uc9d1\uc774 \uc5b4\ub514|\uc0ac\ub294 \ub370"},
        {AskDoing, L"are you doing|are you going|are you off|busy|\ubb50 \ud558\uc138|\ubb50\ud558|\ubb50 \ud558\uace0|\ubb50 \ud574|\uc5b4\ub514 \uac00|\uc5b4\ub514\uac00|\ubc14\uc058"},
        {AskWay, L"where is|where's|where are|how do i get|way to|nearest|looking for|\uc5b4\ub514|\uac00\ub294 \uae38|\uc5b4\ub5bb\uac8c \uac00|\ucc3e\uace0"},
        {AskWork, L"do you do|your job|your work|for a living|\ubb34\uc2a8 \uc77c \ud558|\uc9c1\uc5c5|\uc9c1\uc7a5|\ud558\ub294 \uc77c"},
        {AskFamily, L"family|married|husband|wife|children|kids|\uac00\uc871|\uacb0\ud63c|\ub0a8\ud3b8|\uc544\ub0b4|\uc790\ub140|\uc544\uc774\ub4e4|\ubd80\ubaa8"},
        {AskName, L"your name|who are you|\uc774\ub984|\uc131\ud568|\ub204\uad6c\uc138"},
        {AskHeard, L"heard|gossip|news|rumour|rumor|\uc18c\ubb38|\uc18c\uc2dd|\ub4e4\uc740"},
        {AskIssue, L"wrong|matter|worr|trouble|how are you|your mind|\uac71\uc815|\uace0\ubbfc|\ubb34\uc2a8 \uc77c|\uad1c\ucc2e|\ud798\ub4e4|\uc798 \uc9c0|\uc5b4\ub5bb\uac8c \uc9c0"},
        {AskMore, L"why|go on|tell me more|and then|what else|\uc65c|\uadf8\ub798\uc11c|\uc790\uc138\ud788|\uacc4\uc18d|\ub354 \uc598\uae30"},
        {AskPast, L"grow up|grew up|childhood|born|used to|the war|\uc5b4\ub9b4 \ub54c|\uace0\ud5a5|\ud0dc\uc5b4|\uc790\ub790|\uc61b\ub0a0|\uc804\uc7c1"},
        {AskLike, L"like to|favourite|favorite|hobby|enjoy|\uc88b\uc544\ud558|\ucde8\ubbf8|\uc26c\ub294 \ub0a0"},
        {AskHello, L"hello|hey|good morning|good afternoon|good evening|excuse me|\uc548\ub155|\uc800\uae30\uc694|\uc2e4\ub840"}};
    for (const auto& a : kAsk) if (holds(q, a.words)) return a.t;
    return q.rfind(L"hi", 0) == 0 ? AskHello : NoTopic;
}

// The place a question names: the longest name or word for it in there, and of several the nearest.
int Citizens::find(const std::wstring& question, const Place* at, int here) const {
    size_t longest = 0;
    int best = -1;
    float least = 1e30f;
    const auto letter = [](wchar_t c) { return c >= L'a' && c <= L'z'; };
    // Korean is spaced as the hand has it: a long name counts without its spaces, a short one does not. As in townsfolk/city.py find().
    const auto squeeze = [](std::wstring s) { s.erase(std::remove(s.begin(), s.end(), L' '), s.end()); return s; };
    const std::wstring tight = squeeze(question);
    const auto consider = [&](const std::wstring& n, int i) {
        if (n.empty() || n.size() < longest || i < 0 || i >= places_) return;
        size_t p = question.find(n);
        if (p == std::wstring::npos && n[0] >= 0xAC00 && n.size() > 3 && (n.size() > 4 || n.find(L' ') != std::wstring::npos)) p = tight.find(squeeze(n));
        if (p == std::wstring::npos || (letter(n[0]) && ((p && letter(question[p - 1])) || n.size() < 3))) return;
        if (letter(n.back()) && p + n.size() < question.size() && letter(question[p + n.size()]) && question[p + n.size()] != L's') return;
        const float d = at && here >= 0 && here < places_ ? std::hypot(at[i].x - at[here].x, at[i].z - at[here].z) : 0.f;
        if (n.size() > longest || d < least) { longest = n.size(); best = i; least = d; }
    };
    for (int i = 0; i < places_; ++i)
        for (int ko = 0; ko < 2; ++ko) {
            std::wstring n = lower(place(i, ko != 0, true).c_str());
            if (n.rfind(L"the ", 0) == 0) n = n.substr(4);
            else if (n.rfind(L"a ", 0) == 0) n = n.substr(2);
            if (n.size() > 1) consider(n, i);
        }
    for (int i = 0; i < aliases_; ++i) consider(widen(text(alias_[i * 2])), int(alias_[i * 2 + 1]));
    return best;
}

int Citizens::nearest(const wchar_t* words, const Place* at, int here) const { return find(lower(words), at, here); }
std::wstring Citizens::answer(uint32_t c, const wchar_t* question, const Now& now, bool ko, int& deep, const Place* at, int here,
                              const walkers::Line* doing, bool there) const {
    if (c >= uint32_t(n_)) return {};
    const Topic t = topic(question);
    if (t != AskMore && t != AskIssue && t != AskHelp) deep = 0;
    const int lv = manner(c);
    const auto common = [&](int k) { return pick(common_[(ko ? lv : 0) * Commons + k], ko); };
    // The few sentences made up here, at his level of speech.
    static const wchar_t* const kIs[] = {L"\uc774\uc5d0\uc694.", L"\uc785\ub2c8\ub2e4.", L"\uc774\uc57c."};
    static const wchar_t* const kHas[] = {L"\uc788\uc5b4\uc694", L"\uc788\uc2b5\ub2c8\ub2e4", L"\uc788\uc5b4"};
    wchar_t text[96];
    switch (t) {
    case AskHello: return say(c, Hello, ko);
    case AskName: return say(c, Name, ko);
    case AskAge:
        if (ko) swprintf_s(text, L"%d\uc0b4%s", age(c), kIs[lv]); else swprintf_s(text, L"I'm %d.", age(c));
        return text;
    case AskWork: return say(c, Work, ko);
    case AskHome: return say(c, Home, ko);
    case AskFamily: return say(c, Family, ko);
    case AskPast: return say(c, Past, ko);
    case AskLike: return say(c, Like, ko);
    case AskHeard: return say(c, Heard, ko);
    case AskTold: return say(c, Told, ko);
    case AskThanks: return common(Thanks);
    case AskBye: return common(Bye);
    case AskLara: return common(LaraNew);
    case AskIssue: deep = 1; return issue(c, now.days, ko);
    case AskMore:
    case AskHelp: return ++deep <= 2 && !stage(c, now.days, ko) ? say(c, Decide, ko) : say(c, Closed, ko);
    case AskTime: {
        const int h = now.minute / 60 % 24, m = now.minute % 60;
        if (ko) swprintf_s(text, L"%s %d\uc2dc %d\ubd84%s", h < 12 ? L"\uc624\uc804" : L"\uc624\ud6c4", h % 12 ? h % 12 : 12, m, kIs[lv]);
        else swprintf_s(text, L"It's %d.%02d.", h % 12 ? h % 12 : 12, m);
        return text;
    }
    case AskToday: {
        std::wstring s = today(now.days, ko);
        if (s.empty()) s = !ko ? L"Nothing at all. I've known worse." : lv == 1 ? L"\ubcc4\uc77c \uc5c6\uc2b5\ub2c8\ub2e4. \uadf8\uac83\ub3c4 \ub098\uc058\uc9c0 \uc54a\uc9c0\uc694." : lv == 2 ? L"\ubcc4\uc77c \uc5c6\uc5b4. \uadf8\uac83\ub3c4 \ub098\uc058\uc9c0 \uc54a\uc9c0." : L"\ubcc4\uc77c \uc5c6\uc5b4\uc694. \uadf8\uac83\ub3c4 \ub098\uc058\uc9c0 \uc54a\uc8e0.";
        return s;
    }
    case AskDoing: {
        if (!doing) break;
        std::wstring p = place(doing->place, ko);
        if (doing->purpose == walkers::AtHome || doing->purpose == walkers::ToHome)
            return ko ? std::wstring(L"\uc9d1\uc5d0 \uac00\ub294 \uae38") + kIs[lv] : std::wstring(L"I'm on my way home.");
        if (doing->purpose == walkers::ToStation)            // a stop
            return there ? (ko ? std::wstring(L"\ubc84\uc2a4 \uae30\ub2e4\ub9ac\ub294 \uc911") + kIs[lv] : std::wstring(L"I'm waiting for the bus."))
                         : (ko ? std::wstring(L"\ubc84\uc2a4 \ud0c0\ub7ec \uac00\ub294 \uae38") + kIs[lv] : std::wstring(L"I'm off to catch the bus."));
        std::wstring s = there ? (ko ? std::wstring(L"%\uc5d0 \uc7a0\uae50 ") + kHas[lv] + L"." : std::wstring(L"I'm at % for a bit."))
                               : (ko ? std::wstring(L"%\uc5d0 \uac00\ub294 \uae38") + kIs[lv] : std::wstring(L"I'm off to %."));
        replace(s, L"%", p);
        return s;
    }
    case AskWay: {
        const std::wstring q = lower(question);
        const int to = find(q, at, here);
        if (to < 0) return common(WayNot);
        if (!at || here < 0 || here >= places_) return common(WayNot);
        const float dx = at[to].x - at[here].x, dz = at[to].z - at[here].z, d = std::hypot(dx, dz);
        if (d < 6 * 1024.f) return common(WayHere);
        static const wchar_t* const en_[] = {L"north", L"north-east", L"east", L"south-east", L"south", L"south-west", L"west", L"north-west"};
        static const wchar_t* const ko_[] = {L"\ubd81\ucabd", L"\ubd81\ub3d9\ucabd", L"\ub3d9\ucabd", L"\ub0a8\ub3d9\ucabd", L"\ub0a8\ucabd", L"\ub0a8\uc11c\ucabd", L"\uc11c\ucabd", L"\ubd81\uc11c\ucabd"};
        const int k = int(std::lround(std::atan2(dx, dz) / .7853982f) + 8) % 8;
        std::wstring s = common(Way), full = place(to, ko), bare = place(to, ko, true);
        // "the City Library on Library Road": the second half is where it is
        std::wstring street = full.size() > bare.size() + 1 ? (ko ? full.substr(0, full.size() - bare.size() - 1) : full.substr(bare.size() + 1)) : std::wstring();
        replace(s, L"{place}", bare);
        replace(s, L"{where}", ko ? (street.empty() ? std::wstring(lv == 1 ? L"\uae08\ubc29 \ucc3e\uc2b5\ub2c8\ub2e4" : lv == 2 ? L"\uae08\ubc29 \ucc3e\uc544" : L"\uae08\ubc29 \ucc3e\uc544\uc694") : street + L"\uc5d0 " + kHas[lv]) : street.empty() ? std::wstring(L"easy enough") : street);
        replace(s, L"{way}", ko ? ko_[k] : en_[k]);
        swprintf_s(text, L"%d", (std::max)(1, int(d * 1.35f / 434 / 1.35f / 60 + .5f)));
        replace(s, L"{mins}", text);
        if (ko) particles(s);
        else if (!s.empty() && s[0] >= L'a' && s[0] <= L'z') s[0] = wchar_t(s[0] - 32);
        return s;
    }
    default: break;
    }
    return common(Other);
}
} }
