// See year.h.
#include "year.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "common.h"
#include "kept_file.h"
#include "town_day.h"
#include "weather.h"

namespace trmod { namespace year {
namespace {
const Marked kMarked[] = {
#include "year_days.inl"
};
constexpr int kMarks = int(sizeof kMarked / sizeof *kMarked), kFirst = 87;       // the town began on Saturday, 29 March
constexpr uint32_t kMagic = 0x5241594B, kVersion = 2;                         // "KYAR"
std::atomic<int> g_shift{0}, g_sleep{-1}, g_pass{0}, g_pace{-1}, g_passing{0}, g_fixed{0};
Kept g_kept;
bool g_loaded = false, g_locked = false;
std::atomic<bool> g_dirty{false};
std::wstring g_path, g_later;
std::atomic<ULONGLONG> g_save_at{0};

int minutes_shown() { return town::minutes(daylight::clock_ticks().load(std::memory_order_relaxed)); }
constexpr size_t kWhole = offsetof(Kept, checksum);
uint32_t sum_of(const Kept& k, size_t upto = kWhole) {
    uint32_t h = 2166136261u;
    const auto* p = reinterpret_cast<const uint8_t*>(&k);
    for (size_t i = 0; i < upto; ++i) h = (h ^ p[i]) * 16777619u;
    return h;
}
bool read(const std::wstring& path) {
    std::vector<uint8_t> in;
    Kept k;
    int was = 0;
    const auto looks = [&](const std::vector<uint8_t>& v) {
        k = Kept();
        if (v.size() >= 12) std::memcpy(static_cast<void*>(&k), v.data(), (std::min)(v.size(), sizeof k));
        if (v.size() >= 12 && k.magic == kMagic && k.version > kVersion) return kept::Later;
        constexpr size_t first = offsetof(Kept, news) + 4;     // of version 1: the same, and its checksum
        if (v.size() == first && k.magic == kMagic && k.version == 1 && k.bytes == first && uint32_t(k.news[0]) == sum_of(k, offsetof(Kept, news)) && k.shift >= 0) { k.news[0] = 0; return kept::Whole; }
        return v.size() == sizeof k && k.magic == kMagic && k.version == kVersion && k.bytes == sizeof k && k.checksum == sum_of(k) && k.shift >= 0 ? kept::Whole : kept::Broken;
    };
    kept::Found f = kept::None;
    if (path == g_path) f = kept::read(path, in, 1 << 16, looks, &was);
    else if (kept::bytes(path, in, 1 << 16) == 1 && looks(in) == kept::Whole) f = kept::Good;      // (beside a save: it is only read)
    if (was) log("year: the file was broken and lies aside; %s", was == 1 ? "the one before it is read" : "it begins anew");
    if (f == kept::Good) { g_kept = k; g_shift = k.shift; ++g_passing; return true; }
    if (f == kept::NotOurs) { g_locked = true; log("year: a file that is held, or of a later version, is left alone"); }
    return false;
}
bool write(const std::wstring& path, bool old = true) {
    g_kept.magic = kMagic; g_kept.bytes = sizeof g_kept; g_kept.version = kVersion;
    g_kept.shift = g_shift.load();
    g_kept.checksum = sum_of(g_kept);
    return kept::write(path, &g_kept, sizeof g_kept, nullptr, 0, old);
}
// year day M/D [HOUR]: that day, at that hour; year sleep H; year pace N; year state
void test(const char* cmd) {
    const std::string c = cmd;
    if (const auto more = hooks().more.load(); more && more(cmd)) return;
    weather::set_time_choice(0);
    int m = 0, d = 0;
    float h = -1;
    if (sscanf_s(c.c_str(), "day %d/%d %f", &m, &d, &h) >= 2) {
        go_at(almanac::day_of(m,d),h);
    } else if (sscanf_s(c.c_str(), "sleep %f", &h) == 1) sleep_until(h);
    else if (sscanf_s(c.c_str(), "pace %d", &m) == 1) g_pace = m;
    const auto a = now();
    const auto t = almanac::date(today());
    log("year: %d/%d %.2f h, sky %.2f h; rain %.2f snow %.2f wet %.2f lying %.2f cloud %.2f fog %.2f wind %.2f warm %.0f", t.month, t.day, hour(),
        sky_hour(daylight::clock_ticks().load()), a.rain, a.snow, a.wet, a.cover, a.cloud, a.fog, a.wind, a.warm);
}
void load() {
    if (g_loaded) return;
    g_loaded = true;
    if (cfg_testing()) hooks().test = &test;
    wchar_t root[MAX_PATH] = {};
    if (cfg_testing()) {
        const DWORD n = GetTempPathW(MAX_PATH, root);
        const int id = cfg_int(L"test", L"year", 0);
        if (n && n < MAX_PATH - 40 && id > 0) g_path = std::wstring(root) + L"TRR-year-test-" + std::to_wstring(id) + L".bin";
    } else {
        const DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", root, MAX_PATH);
        if (n && n < MAX_PATH - 40) {
            g_path = std::wstring(root) + L"\\TRR";
            if (!CreateDirectoryW(g_path.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) g_path.clear();
            else g_path += L"\\Kingsmere-year.bin";
        }
    }
    if (!g_path.empty()) read(g_path);
    if (!g_later.empty()) { read(g_later); g_later.clear(); }
}
std::wstring beside(const std::wstring& folder, unsigned long long save) {
    wchar_t s[40];
    swprintf_s(s, L"\\%016llX.kyr", save);
    return folder + s;
}
}

int count() {
    const int fixed = g_fixed.load(std::memory_order_relaxed);
    if (fixed >= 101 && fixed <= 1231) return almanac::day_of(fixed / 100, fixed % 100);
    return kFirst + minutes_shown() / 1440;
}
int today() {
    // [weather] date = 916 looks at 16 September whatever the day (month and day in one number, 0 the town's own).
    static std::atomic<ULONGLONG> asked{0};
    const ULONGLONG t = GetTickCount64();
    if (t - asked.load(std::memory_order_relaxed) >= 2000) { asked = t; g_fixed = cfg_int(L"weather", L"date", 0); }
    return count() % kDays;
}
float hour() {
    const int ticks = daylight::clock_ticks().load(std::memory_order_relaxed), t = weather::light_ticks(ticks);
    return (float(town::minutes(t) % 1440) + float(t % 90) / 90.f) / 60.f;
}
Air now() { return air(today(), hour()); }
float sun_at_noon() {
    const bool chosen = weather::test_hour().load(std::memory_order_relaxed) >= 0 || weather::state().shown.load(std::memory_order_relaxed) >= 0;
    return !chosen && weather::exposure().load() >= 0 ? 0.f : noon_height(today());
}
float sky_hour(int ticks) {
    // A scene's hour, a test's, or one held in the panel is what is wanted to be seen: it is not stretched.
    const int t = weather::light_ticks(ticks);
    const float h = (float(town::minutes(t) % 1440) + float(t % 90) / 90.f) / 60.f;
    return t == ticks ? painted_hour(today(), h) : h;
}
daylight::Light light(int ticks) {
    const float h = sky_hour(ticks);
    int t = int((h * 60.f - 480.f) * 90.f);
    if (t < 0) t += 1440 * 90;
    daylight::Light l = daylight::sample(t);
    l.hour = hour();
    return l;
}

int marked(const Marked** list) { *list = kMarked; return kMarks; }
int marked_on(int day) {
    int found = -1;
    for (int i = 0; i < kMarks; ++i) if (day >= kMarked[i].first && day <= kMarked[i].last) { found = i; if (day == kMarked[i].first) break; }
    return found;
}
int next_marked(int day) {
    for (int i = 0; i < kMarks; ++i) if (kMarked[i].first > day) return i;
    return 0;
}

void go(int day) {
    const int on = (((day - count()) % kDays) + kDays) % kDays;
    if (!on) return;
    // Too far on for the clock's number: the years are all this one anyway.
    const int years = g_shift.load() > 16000000 ? g_shift.load() / (kDays * 1440) * kDays : 0;
    g_shift += (on - years) * 1440;
    daylight::clock_ticks() += (on - years) * 1440 * 90;
    ++g_passing;
    keep();
    const auto d = almanac::date(day);
    log("year: %d/%d", d.month, d.day);
}
// The Places menu is also available outside a test session.
void go_at(int day,float h) {
    weather::set_time_choice(0);
    go(day);
    if (h<0) return;
    weather::test_hour()=-1.f;
    const int on=int(h*60+.5f)-minutes_shown()%1440;
    g_shift+=on;
    daylight::clock_ticks()+=on*90;
    ++g_passing;
}
void sleep_until(float h) {
    weather::set_time_choice(0);                           // an hour held in the panel would hold it still
    g_sleep = int(h * 60 + .5f) % 1440;
}
void pass(int minutes) {
    weather::set_time_choice(0);
    g_pass = (std::max)(0, minutes);
}
int pace() {
    if (g_pace.load() < 0) g_pace = (std::max)(0, (std::min)(kPaces - 1, cfg_int(L"weather", L"day_length", 1)));
    return g_pace.load();
}
void set_pace(int i) {
    g_pace = (i % kPaces + kPaces) % kPaces;
    cfg_set_int(L"weather", L"day_length", g_pace.load());
}
double rate() { static const double r[kPaces] = {3, 1, .4, .05}; return r[pace()]; }
int step() {
    static int n = 0;
    ++n;
    switch (pace()) {
    case 0: { static const int q[] = {2, 3, 4, 3}; return q[n & 3]; }          // uneven: others look at the ticks by remainders
    case 1: return 1;
    case 2: return n % 5 < 2;
    default: return n % 20 == 0;
    }
}
int leap() {
    if (const int on = g_pass.exchange(0)) { ++g_passing; return on * 90; }
    const int to = g_sleep.exchange(-1);
    if (to < 0) return 0;
    const int m = minutes_shown() % 1440;
    int go_ = (to - m + 1440) % 1440;
    if (go_ < 30) go_ += 1440;
    ++g_passing;
    return go_ * 90;
}
void tick(int raw) {
    load();
    // The last Sundays of March and October: at one it is two; at two it is one again.
    const int m = town::minutes(raw + g_shift.load() * 90), day = kFirst + m / 1440, on = day % kDays, min_ = m % 1440;
    if (g_kept.turned != day) {
        if (on == almanac::kSummerFrom && min_ >= 60 && min_ < 70) { g_shift += 60; g_kept.turned = day; keep(); log("year: the clocks go on"); }
        if (on == almanac::kSummerTo && min_ >= 120 && min_ < 130) { g_shift += -60; g_kept.turned = day; keep(); log("year: the clocks go back"); }
    }
    if (g_dirty && GetTickCount64() > g_save_at) {
        g_dirty = false;
        if (!g_locked && !g_path.empty() && !write(g_path)) {
            static bool told = false;
            if (!told) log("year: could not save (%lu); tried again every ten seconds", GetLastError());
            told = true;
            g_save_at = GetTickCount64() + 10000;
            g_dirty = true;
        }
    }
}
int show(int raw) { return raw + g_shift.load() * 90; }
int passing() { return g_passing.load(); }

Kept& kept() { return g_kept; }
void keep() { if (!g_dirty) { g_dirty = true; g_save_at = GetTickCount64() + 1500; } }
void keep_beside(const std::wstring& folder, unsigned long long save) { if (g_loaded) write(beside(folder, save), false); }
void recall_from(const std::wstring& folder, unsigned long long save) {
    const std::wstring path = beside(folder, save);
    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) return;
    if (g_loaded) { if (read(path)) keep(); } else g_later = path;
}
} }
