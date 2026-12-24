// See hud.h.
#include <windows.h>

#include <algorithm>

#include "common.h"
#include "hud.h"
#include "keys.h"

namespace trmod {
namespace hud {
namespace {

constexpr uint64_t kStays = 330, kTells = 8000;
std::atomic<uint64_t> g_still{0};
SRWLOCK g_lock = SRWLOCK_INIT;
struct Slot { Said said; Hints hints; uint64_t said_ms = 0, hints_ms = 0; } g_slot[Froms];
std::wstring g_note;
float g_note_age = 9;
uint64_t g_note_ms = 0;
std::wstring g_told;
uint64_t g_told_ms = 0;
Panel g_panel;
uint64_t g_panel_ms = 0;
Hand g_hand;
std::wstring g_clock;
int g_medal = -1;
uint64_t g_clock_ms = 0;
std::atomic<uint64_t> g_reads_ms{0};
std::atomic<float> g_side{0};
std::atomic<bool> g_lasting{false};

uint64_t mix(uint64_t h, uint64_t v) { return (h ^ v) * 1099511628211ull; }
uint64_t of(const std::wstring& s, uint64_t h) {
    for (wchar_t c : s) h = mix(h, c);
    return mix(h, 0x1F);
}

}  // namespace

uint64_t clock_ms() { const uint64_t t = g_still.load(std::memory_order_relaxed); return t ? t : GetTickCount64(); }
void still(uint64_t ms) { g_still = ms; }

void say(From from, const Said& s) {
    shortage::Hold hold(g_lock);
    g_slot[from].said = s;
    g_slot[from].said_ms = s.words.empty() ? 0 : clock_ms();
}
void keys_for(From from, const Hints& h) {
    shortage::Hold hold(g_lock);
    g_slot[from].hints = h;
    g_slot[from].hints_ms = h.empty() ? 0 : clock_ms();
}
void panel(const Panel* p) {
    shortage::Hold hold(g_lock);
    if (p) g_panel = *p;
    g_panel_ms = p ? clock_ms() : 0;
}
Hand hand() {
    shortage::Hold hold(g_lock);
    const Hand h = g_hand;
    g_hand.moved = false;
    g_hand.clicks = g_hand.backs = g_hand.notches = 0;
    hold.done();
    return h;
}
void hand_on(const Hand& h) {
    shortage::Hold hold(g_lock);
    g_hand.moved = g_hand.moved || h.moved;
    g_hand.row = h.row;
    g_hand.clicks += h.clicks;
    g_hand.backs += h.backs;
    g_hand.notches += h.notches;
}
void clock(const std::wstring& words, int medal) {
    shortage::Hold hold(g_lock);
    g_clock = words;
    g_medal = medal;
    g_clock_ms = words.empty() ? 0 : clock_ms();
}
void note(const std::wstring& words, float age) {
    shortage::Hold hold(g_lock);
    g_note = words;
    g_note_age = age;
    g_note_ms = words.empty() ? 0 : clock_ms();
}

void tell(const std::wstring& words) {
    shortage::Hold hold(g_lock);
    g_told = words;
    g_told_ms = words.empty() ? 0 : clock_ms();
}

void reading(float side) {
    g_side.store(side, std::memory_order_relaxed);
    g_reads_ms.store(side < 0 ? 0 : clock_ms(), std::memory_order_relaxed);
    if (side >= 0) away();
}
void lasting(bool there) { g_lasting.store(there, std::memory_order_relaxed); }
void away() { away_ms().store(clock_ms(), std::memory_order_relaxed); }
void film() { film_ms().store(clock_ms(), std::memory_order_relaxed); }
Place sheet(int w, int h, float wide, float high) {
    const float s = (std::min)(float(w) / 1920.f, float(h) / 1080.f), top = (float(h) - 1080.f * s) * .5f;      // as look::page lays it out
    const float ratio = wide / (std::max)(1.f, high), most = float(w) - 108 * s;
    float from = kReadTop;
    if (g_lasting.load(std::memory_order_relaxed) && (float(w) - (kReadFoot - from) * s * ratio) * .5f < 352 * s) from = 128;
    const float hh = (std::min)((kReadFoot - from) * s, most / ratio), ww = hh * ratio;
    const Place p{(float(w) - ww) * .5f, top + from * s + ((kReadFoot - from) * s - hh) * .5f, ww, hh};
    reading(p.x / s);
    return p;
}

std::wstring token(const std::wstring& key) {
    static const struct { const wchar_t* was; const wchar_t* is; } k[] = {
        {L"E", L"{use}"}, {L"Esc", L"{back}"}, {L"Space", L"{space}"}, {L"\u2190 \u2192", L"{leftright}"}, {L"\u2191 \u2193", L"{updown}"},
        {L"\u2191\u2193", L"{updown}"}, {L"\u2190\u2192", L"{leftright}"}, {L"Enter", L"{enter}"}, {L"O", L"{pager}"}};
    if (key.empty() || key[0] == L'{') return key;
    for (const auto& q : k) if (key == q.was) return q.is;
    return L"{" + key + L"}";
}

std::wstring line_of(const Hints& list, bool pad, bool korean) {
    std::wstring out;
    const std::wstring gap = L"      ";
    bool lost = false, use = false;
    for (const auto& q : list) {
        std::wstring t = token(q.first);
        if (pad && list[0].first == L"1") t = q.first == L"1" ? L"{left}" : q.first == L"2" ? L"{up}" : q.first == L"3" ? L"{right}" : t;   // three answers: the cross
        // A pad has no letters: what they do is reached by moving to the thing and pressing it.
        const bool of_ours = t.size() > 2 && keys::key_named(t.c_str() + 1, int(t.size()) - 2) != keys::None;
        if (pad && !t.empty() && (!of_ours || !keys::cap(t.c_str() + 1, int(t.size()) - 2).there)) { lost = true; continue; }
        if (t == L"{use}") use = true;
        out += (out.empty() ? L"" : gap) + (t.empty() ? L"" : t + L" ") + q.second;
    }
    if (lost) {
        const std::wstring first = std::wstring(L"{around} ") + (korean ? L"\uace0\ub974\uae30" : L"Choose") + (use ? L"" : gap + L"{use} " + (korean ? L"\ub204\ub974\uae30" : L"Press"));
        out = first + (out.empty() ? L"" : gap) + out;
    }
    return out;
}

Seen seen(uint64_t now) {
    Seen s;
    shortage::Hold hold(g_lock);
    for (const auto& q : g_slot) {
        if (!s.speaks && q.said_ms && now < q.said_ms + kStays) { s.said = q.said; s.speaks = true; }
    }
    Hints h;
    for (const auto& q : g_slot)
        if (h.empty() && q.hints_ms && now < q.hints_ms + kStays) h = q.hints;
    if (g_note_ms && now < g_note_ms + kStays && g_note_age < 5) { s.note = g_note; s.note_age = g_note_age; }
    const uint64_t read_ms = g_reads_ms.load(std::memory_order_relaxed);
    s.reads = read_ms && now < read_ms + kStays;
    s.side = s.reads ? g_side.load(std::memory_order_relaxed) : 0;
    if (s.reads && g_told_ms) g_told_ms = now;                    // it waits
    if (g_told_ms && now < g_told_ms + kTells) { s.note = g_told; s.note_age = 5 * float(now - g_told_ms) / float(kTells); }
    if (g_clock_ms && now < g_clock_ms + kStays) { s.clock = g_clock; s.medal = g_medal; }
    if (g_panel_ms && now < g_panel_ms + kStays) { s.panel = g_panel; s.has_panel = true; h = g_panel.keys; }
    hold.done();
    s.corner = corner().load(std::memory_order_relaxed);
    s.keys = h.empty() ? L"" : line_of(h, keys::device() != keys::Keyboard, quest_in_korean());
    s.of = of(s.keys, of(s.note, of(s.said.words, of(s.said.who, of(s.clock, 14695981039346656037ull)))));
    s.of = mix(mix(mix(s.of, uint64_t(s.medal + 2)), uint64_t(s.corner)), s.reads ? 3 + uint64_t(s.side) : 0);
    if (s.has_panel) {
        const Panel& p = s.panel;
        s.of = of(p.title, of(p.side, of(p.under, of(p.foot, mix(s.of, uint64_t(p.at + 1))))));
        for (const auto& r : p.rows) s.of = of(r.text, of(r.value, mix(s.of, r.off * 2u + r.turns)));
    }
    return s;
}
bool speaking() {
    const uint64_t now = clock_ms();
    shortage::Hold hold(g_lock, true);
    bool any = false;
    for (const auto& q : g_slot) any = any || (q.said_ms && now < q.said_ms + kStays);
    hold.done();
    return any;
}

std::wstring piece(const std::vector<std::wstring>& rows, float done, int lines) {
    std::wstring out;
    if (rows.empty()) return out;
    size_t all = 0, at = 0, first = 0;
    for (const auto& r : rows) all += r.size() + 1;
    const size_t said = size_t((std::max)(0.f, (std::min)(.9999f, done)) * float(all));
    for (size_t i = 0; i < rows.size(); ++i) {
        if (i % size_t(lines) == 0) {
            if (at > said) break;
            first = i;
        }
        at += rows[i].size() + 1;
    }
    for (size_t i = first; i < rows.size() && i < first + size_t(lines); ++i) out += (i > first ? L"\n" : L"") + rows[i];
    return out;
}

}  // namespace hud
}  // namespace trmod
