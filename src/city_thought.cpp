// See city_thought.h.
#include "city_thought.h"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstring>
#include <cwchar>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "city_fame.h"
#include "city_mind.h"

namespace trmod { namespace thought {
namespace {
struct Said {                                               // the companion's half, as last read
    Give give;
    Ready ready[kNear];
    Shown shown, beat;
    wchar_t breath[32];
    More more;
    Moved moved[kMoves];
    Wait waits[kWaits];
    Budget budget;
};
static_assert(sizeof(Said) == sizeof(Block) - offsetof(Block, give), "the second half of the block, whole");
Said said = {};
uint32_t owner = 0, applied = 0;
bool asleep = false;
std::atomic<uint32_t> count[8];                             // Budget, for the menu's thread

template <size_t N> void put(wchar_t (&to)[N], const std::wstring& s) { wcsncpy_s(to, s.c_str(), _TRUNCATE); }
void words(Words& to, uint32_t deed, uint8_t twist) {
    put(to.en, minds::deed_words(deed, twist, false));
    put(to.ko, minds::deed_words(deed, twist, true));
}
void person(Mind& to, uint32_t citizen, float score, double minute, double town, bool ko, uint8_t (*car)(uint32_t) = nullptr) {
    to = {};
    to.citizen = citizen;
    to.score = score;
    if (citizen == kNobody) return;
    const minds::State s = minds::state(citizen, minute);
    std::memcpy(to.need, s.need, sizeof to.need);
    std::memcpy(to.feel, s.feel, sizeof to.feel);
    to.stress = s.stress; to.energy = s.energy; to.mood = s.mood; to.why_need = s.why_need;
    put(to.why.en, minds::why_words(citizen, s, false));
    put(to.why.ko, minds::why_words(citizen, s, true));
    const minds::Bond b = minds::bond(citizen);
    const int8_t scale[5] = {b.trust, b.liking, b.respect, b.fear, b.debt};
    std::memcpy(to.bond, scale, sizeof scale);
    to.more[0] = b.admiration; to.more[1] = b.envy; to.more[2] = b.wariness;
    to.fame = uint8_t((std::max)(0.f, (std::min)(1.f, b.fame)) * 100);
    to.talks = b.talks;
    to.since = b.last < 0 ? -1.f : float(minute - b.last);
    minds::Memory m[4];
    const int n = minds::memories(citizen, minute, m, 4);
    for (int i = 0; i < n; ++i) {
        to.seen[i].ago = float(minute - m[i].when);
        to.seen[i].source = m[i].source; to.seen[i].depth = m[i].depth;
        to.seen[i].feeling = m[i].feeling; to.seen[i].strength = m[i].strength;
        words(to.seen[i].what, m[i].deed, m[i].twist);
    }
    minds::News w[6];
    const int k = minds::heard(citizen, minute, w, 6);
    for (int i = 0, at = 0; i < k && at < 2; ++i) {
        if (!w[i].hops) continue;                           // his own eyes: that stands among the memories
        minds::Deed d;
        to.news[at].ago = float(minute - w[i].when);
        to.news[at].from = w[i].from;
        to.news[at].hops = w[i].hops; to.news[at].twist = w[i].twist;
        to.news[at].lara = minds::deed_of(w[i].deed, d) && (d.who == minds::kLara || d.to == minds::kLara);
        words(to.news[at++].what, w[i].deed, w[i].twist);
    }
    // What is told of her, never of a chapter she has not finished (city_fame.h).
    const fame::Knows f = fame::knows(citizen, town);
    to.knows = uint8_t((f.face ? 3 : f.name ? 2 : 1) | (car ? (car(citizen) & 15) << 2 : 0));
    if (!f.name) return;
    put(to.facts, fame::facts(citizen, town, ko));
    put(to.tale, fame::line(citizen, town, fame::AboutIt, ko));
    if (f.face) put(to.greet, fame::line(citizen, town, fame::ToHer, ko));
}
}

void sleeping(bool on) { asleep = on; }

bool connected() { return owner!=0; }
void write(Block& b, const Now& now) {
    if(now.frame)b.frame=*now.frame;else b.frame.serial=0;
    b.ask = {kMagic, now.tick, uint32_t((std::max)(0., now.minute)), now.flags | (asleep ? Sleeping : 0u),
             {now.pair[0], now.pair[1]}, now.listened, now.finished};
    minds::Candidate c[6];
    const int n = minds::candidates(c, 6);
    int at = 0;
    const bool ko = now.flags & Korean;
    if (now.with != kNobody) person(b.near_[at++], now.with, 1000, now.minute, now.town, ko, now.car);
    for (int i = 0; i < n && at < kNear; ++i)
        if (c[i].citizen != now.with) person(b.near_[at++], c[i].citizen, c[i].score, now.minute, now.town, ko, now.car);
    for (; at < kNear; ++at) person(b.near_[at], kNobody, 0, 0, 0, ko);
    for (int i = 0; i < kOn; ++i) b.on[i] = i < now.on_n ? now.on[i] : On{};
}

int read(const Block& b) {
    std::memcpy(&said, &b.give, sizeof said);
    if (said.give.magic != kMagic) { lost(); return 0; }
    for (Ready& r : said.ready) {
        r.first[127] = 0;
        for (auto& q : r.ask) q[95] = 0;
    }
    said.breath[31] = 0;
    for (Line& l : said.more.line) l.text[191] = 0;
    const uint32_t* v = &said.budget.state;
    for (int i = 0; i < 8; ++i) count[i] = v[i];
    // A new companion begins to count anew; what an earlier one moved has been applied, or is lost with it.
    if (said.give.owner != owner) { owner = said.give.owner; applied = 0; }
    int fresh = 0;
    if (said.give.moved - applied > uint32_t(kMoves)) applied = said.give.moved - kMoves;
    for (; applied != said.give.moved; ++applied, ++fresh) {
        const Moved& m = said.moved[applied % kMoves];
        if (m.citizen > 0xFFFF || m.deed >= minds::DeedKinds || m.promise >= minds::DeedKinds || m.outcome > minds::Harmed)
            continue;
        minds::Talk t = {m.scale[0], m.scale[1], m.scale[2], m.scale[3], m.scale[4], {}, m.deed};
        std::memcpy(t.feel, m.feel, sizeof t.feel);
        // A secret given away is a deed of its own, and the two have it out in the evening. If the game knows of none, it is
        // a talk that has gone badly.
        const bool told = m.deed == minds::Revealed && m.due >= 0 && m.due <= 65535.f && m.matter != kNobody &&
                          minds::lara_tells(uint32_t(m.due), m.citizen, int(m.matter));
        if (!told) minds::talked(m.citizen, b.ask.minute, t);
        if (m.promise && m.due > float(b.ask.minute)) minds::promised(m.citizen, m.due, m.promise);
        if (m.outcome && m.matter != kNobody)
            minds::consequence(m.citizen, m.matter, b.ask.minute, minds::Outcome(m.outcome));
    }
    return fresh;
}

void lost() {
    said = {};
    owner = applied = 0;
    for (auto& c : count) c = 0;
}

void exchange(const Now& now) {
    const HANDLE h = OpenFileMappingW(FILE_MAP_WRITE, FALSE, L"Local\\TRR.Home.World.v9.thought");
    if (!h) { lost(); return; }
    if (Block* b = static_cast<Block*>(MapViewOfFile(h, FILE_MAP_WRITE, 0, 0, sizeof(Block)))) {
        write(*b, now);
        read(*b);
        UnmapViewOfFile(b);
    }
    CloseHandle(h);
}

const Ready* ready(uint32_t citizen) {
    if (citizen != kNobody && owner)
        for (const Ready& r : said.ready) if (r.citizen == citizen && r.ask[0][0]) return &r;
    return nullptr;
}
const Shown* shown(uint32_t serial) { return owner && serial && said.shown.serial == serial ? &said.shown : nullptr; }
const Shown* beat(uint32_t serial, const wchar_t** breath) {
    if (!owner || !serial || said.beat.serial != serial) return nullptr;
    if (breath) *breath = said.breath;
    return &said.beat;
}
const More* more(uint32_t serial) { return owner && serial && said.more.serial == serial ? &said.more : nullptr; }
const Wait* waits(int& n) {
    n = 0;
    if (!owner) return nullptr;
    while (n < kWaits && said.waits[n].why && said.waits[n].citizen != kNobody) ++n;
    return said.waits;
}
Budget budget() {
    Budget b;
    uint32_t* v = &b.state;
    for (int i = 0; i < 8; ++i) v[i] = count[i];
    return b;
}
void budget_text(wchar_t* out, int n, bool ko) {
    const Budget b = budget();
    out[0] = 0;
    if (b.state == Off || b.state > Resting) return;
    static const wchar_t* const kState[5][2] = {{L"", L""}, {L"", L""}, {L"running low, ", L"\uc5bc\ub9c8 \uc548 \ub0a8\uc74c, "},
        {L"spent, ", L"\ud55c\ub3c4 \uc18c\uc9c4, "}, {L"resting, ", L"\uc7a0\uc2dc \uc27c, "}};
    if (b.hour_most)
        swprintf_s(out, size_t(n), ko ? L"%ls\uc774\ubc88 \uc2dc\uac04 %u%%, \uc624\ub298 %u%%, AI \uc5c6\uc774 %u%%"
                                      : L"%lshour %u%%, day %u%%, %u%% without AI",
                   kState[b.state][ko], b.hour / ((std::max)(1u, b.hour_most / 100)), b.day / ((std::max)(1u, b.day_most / 100)), b.share);
    else
        swprintf_s(out, size_t(n), ko ? L"%ls\uc624\ub298 %u \ud1a0\ud070, AI \uc5c6\uc774 %u%%" : L"%ls%u tokens today, %u%% without AI",
                   kState[b.state][ko], b.day, b.share);
}
} }
