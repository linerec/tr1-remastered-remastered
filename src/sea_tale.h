// What the people by the water say is in the fog, and how one comes to see it: who tells which piece of it, what of that is true,
// and what the place itself answers while she tries. Contract: SEA.md. No game and no renderer in it (test/sea_tale_test.cpp);
// sea_play.inl joins it to them. Control thread. Until she has heard of it there is nothing: no hour and no place brings it.
#pragma once
#include "tide_tables.h" // JOY tide
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace trmod { namespace seatale {
enum Piece : uint8_t { Where, When, What, Pieces };
enum Spot : uint8_t { MoleEnd, PierEnd, BoatSlip, BeachSteps, NetLofts, Spots };
enum Hour : uint8_t { FirstLight, LastBus, LampTime, TideTurn, Hours };
enum Deed : uint8_t { StandStill, ThrowCoin, TurnBack, WalkSlow, KnockThrice, AnswerHorn, Deeds };
enum Course : uint8_t { Passes, Stands, Rises, Courses };
constexpr int kMany[Pieces] = {Spots, Hours, Deeds};

// Where she has to be: blocks of the map, and which way the open sea lies (degrees, 0 north, 90 east).
struct At { float u, v, out, near_; };                               // near_: metres within which the deed counts
constexpr At kAt[Spots] = {{408.9f, 181.5f, 100, 13}, {436.6f, 80.8f, 92, 13}, {349.f, 121.2f, 98, 14}, {334.6f, 26.f, 95, 14}, {347.4f, 130.6f, 98, 12}};
constexpr float kMetre = 1.f / 2.3594f;                              // of a block

inline uint32_t mix(uint32_t a, uint32_t b) {
    uint32_t h = a * 0x9e3779b1u ^ (b + 0x7f4a7c15u) * 0x85ebca6bu;
    h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; return h ^ (h >> 15);
}
inline float wrap(float d) { return d - 360 * std::floor((d + 180) / 360); }
inline float smooth(float a, float b, float x) { x = (std::max)(0.f, (std::min)(1.f, (x - a) / (b - a))); return x * x * (3 - 2 * x); }

// The nearest turn to midnight on this leaf, to the printed minute.
inline float turn_of_tide(int day) {
    static thread_local int last=-1, at=0;
    if (day!=last) {
        last=day;
        const tide::Page p(day);
        const int early=p.row[0].minute, late=p.row[(std::max)(0,p.count-1)].minute;
        at=early<1440-late ? early : late;
    }
    return at%1440/60.f;
}
// How long still until that hour: 0 while it is that hour. day: the one the clock shows.
inline float until(Hour w, int day, float hour) {
    const auto window = [&](float from, float to) { const float a = std::fmod(from - hour + 48, 24.f), l = std::fmod(to - from + 48, 24.f); return a == 0 || 24 - a <= l ? 0.f : a; };
    switch (w) {
    case FirstLight: return window(4.9f, 6.3f);
    case LastBus: return window(.1f, 2.f);
    case LampTime: return window(18.9f, 20.3f);
    default: { const float t = turn_of_tide(day); return window(t - .75f, t + .75f); }
    }
}

constexpr uint32_t kNobody = ~0u;
constexpr int kKeepers = 9;
struct Keeper { uint32_t who = kNobody; uint8_t piece = 0, says = 0, told = 0, pad = 0; };   // told: 1 she has it of him, 2 he has asked her "Well?"
struct Book {                                                        // as it is saved
    uint32_t magic = 0x31414553u, seed = 0, town = 0;                // town: mark of the people it was drawn among
    uint8_t way[Pieces] = {}, last = Courses, seen = 0, heard = 0, passed = 0, spare = 0;     // spare: 1 somebody still has to ask her "Well?"; heard: bits, a piece she has from anybody; passed: talking pairs by the water she has walked past
    int32_t again = -1;                                              // minute of the town from which the next way may be told
    Keeper keeper[kKeepers];
    bool knows() const { return heard != 0; }
    const Keeper* of(uint32_t who) const { for (const Keeper& k : keeper) if (k.who == who && who != kNobody) return &k; return nullptr; }
    Keeper* of(uint32_t who) { return const_cast<Keeper*>(static_cast<const Book*>(this)->of(who)); }
};
static_assert(sizeof(Book) == 96, "saved");

// A new way, and what each of the nine makes of it: of three with the same piece two have it right, the first of them always.
inline void draw(Book& b) {
    const uint32_t s = mix(b.seed, 77u + b.seen);
    const uint8_t was[Pieces] = {b.way[0], b.way[1], b.way[2]};
    for (int p = 0; p < Pieces; ++p) {
        b.way[p] = uint8_t(mix(s, uint32_t(p)) % uint32_t(kMany[p]));
        if (b.seen && b.way[p] == was[p]) b.way[p] = uint8_t((b.way[p] + 1) % kMany[p]);
    }
    int count[Pieces] = {};
    for (int i = 0; i < kKeepers; ++i) {
        Keeper& k = b.keeper[i];
        k.piece = uint8_t((i + s) % Pieces);
        const int n = count[k.piece]++, liar = 1 + int(mix(s, 40u + k.piece) % 2);
        k.says = n == liar ? uint8_t((b.way[k.piece] + 1 + mix(s, 50u + uint32_t(i)) % uint32_t(kMany[k.piece] - 1)) % kMany[k.piece]) : b.way[k.piece];
        k.told = 0; k.who = kNobody;
    }
    b.heard = 0; b.passed = 0;
}
inline void begin(Book& b, uint32_t seed, uint32_t town = 0) {
    b = Book{};
    b.seed = seed; b.town = town;
    draw(b);
}
// Whoever she comes upon by the water has the next piece: one she has nothing of before the others. Null: all have been told her.
inline Keeper* seat(Book& b, uint32_t who) {
    if (who == kNobody) return nullptr;
    if (Keeper* k = b.of(who)) return k;
    Keeper* best = nullptr; int most = -1;
    for (Keeper& k : b.keeper) {
        if (k.told & 1) continue;                                    // (one who has never come to speak of it gives his piece away)
        const int w = ((b.heard >> k.piece) & 1 ? 0 : 2) + (k.who == kNobody ? 1 : 0);
        if (w > most) { most = w; best = &k; }
    }
    if (best) best->who = who;
    return best;
}
inline Course next_course(const Book& b) {
    const int k = int(mix(b.seed, 900u + b.seen) % (b.last < Courses ? 2 : 3));
    return Course(b.last < Courses ? (b.last + 1 + k) % Courses : k);
}

// ---- hearing of it
inline bool may_tell(const Book& b, int minute) { return minute >= b.again; }
// Two who talk by the water and she within hearing: one time in three, and surely the third time. Whether it is about that.
inline bool overhears(Book& b, uint32_t who, int minute) {
    if (!may_tell(b, minute)) return false;
    if (const Keeper* k = b.of(who)) if (k->told) return false;
    const int n = b.passed; if (b.passed < 250) ++b.passed;
    return b.knows() || n >= 2 || mix(b.seed + uint32_t(minute), who) % 3 == 0;
}
inline bool hears(Book& b, uint32_t who) {                           // she has it of him now. True: it is new to her
    Keeper* k = seat(b, who);
    if (!k || (k->told & 1)) return false;
    k->told |= 1; b.heard |= uint8_t(1u << k->piece);
    return true;
}
struct Told { uint8_t piece, says, voices; };                        // her list: what she has been told, and by how many
inline int told(const Book& b, Told* out, int room) {
    int n = 0;
    for (int p = 0; p < Pieces; ++p) for (int s = 0; s < kMany[p]; ++s) {
        int v = 0;
        for (const Keeper& k : b.keeper) v += (k.told & 1) && k.piece == p && k.says == s;
        if (v && n < room) out[n++] = {uint8_t(p), uint8_t(s), uint8_t(v)};
    }
    return n;
}
inline bool has(const Book& b, Piece p, int says) { for (const Keeper& k : b.keeper) if ((k.told & 1) && k.piece == p && k.says == says) return true; return false; }

// ---- trying it
struct Her { float u = 0, v = 0, yaw = 0, face = 0, speed = 0; int day = 0, minute = 0; float hour = 0; bool foot = true, press = false, horn = false; };   // yaw: whither the lens looks, face: she herself, degrees like At::out; speed: metres a second; horn: the light's horn has just fallen silent
enum Offer : uint8_t { NoOffer, OfferCoin, OfferKnock, OfferCall };
enum Cue : uint8_t { NoCue, CueCoin, CueKnock, CueAnswer, CueCall, CueBegin };               // CueAnswer: from under the stone, or from out there
struct Try {                                                         // of the moment, not saved
    float hush = 0, cold = 0, fog = 0;                               // how far the gulls are silent, breath to be seen, the fog that comes in, 0..1
    float held = 0, wait = -1, quiet = 0;
    int knocks = 0, spot = -1;
    bool ran = false, inside = false;
    Offer offer = NoOffer;
};
inline float away(const Her& h, int spot) { return std::hypot(h.u - kAt[spot].u, h.v - kAt[spot].v) / kMetre; }
inline Cue step(Book& b, Try& t, const Her& h, float dt) {
    t.offer = NoOffer; t.spot = -1;
    const bool on = b.knows() && may_tell(b, h.minute) && h.foot;
    const float to = on ? away(h, b.way[Where]) : 9e9f;
    const bool hour = on && until(Hour(b.way[When]), h.day, h.hour) == 0;
    const auto run = [&](float& v, float goal, float up, float down) { v += (std::max)(-dt / down, (std::min)(dt / up, goal - v)); };
    // The right place lets her feel it at any hour; at the right hour the fog comes in, thicker with every step.
    run(t.hush, smooth(70, 26, to), 4, 8);
    run(t.cold, smooth(48, 18, to) * (hour ? 1.f : .7f), 6, 6);
    run(t.fog, hour ? .35f * smooth(260, 120, to) + .65f * smooth(130, 24, to) : 0.f, 45, 30);
    for (int s = 0; on && s < Spots; ++s) if (away(h, s) < kAt[s].near_) t.spot = s;
    if (t.wait >= 0) {                                               // it has been done: the horn, a breath, and something answers
        const float was = t.wait; t.wait += dt;
        if (was < 3.2f && t.wait >= 3.2f && b.way[What] == KnockThrice) return CueAnswer;
        if (t.wait >= 6.5f) { t.wait = -1; return CueBegin; }
        return NoCue;
    }
    const bool here = t.spot == b.way[Where] && hour && t.fog > .5f;
    // What can be done with the hands is offered wherever she has been told of the deed, also at a wrong place: nothing comes of it there.
    if (t.spot >= 0 && h.speed < .6f) {
        if (has(b, What, ThrowCoin)) t.offer = OfferCoin;
        if (has(b, What, KnockThrice)) t.offer = OfferKnock;
        if (has(b, What, AnswerHorn) && (h.horn || t.quiet > 0)) t.offer = OfferCall;
    }
    t.quiet = h.horn ? 5.f : (std::max)(0.f, t.quiet - dt);
    Cue cue = NoCue; bool done = false;
    if (h.press && t.offer == OfferCoin) { cue = CueCoin; done = here && b.way[What] == ThrowCoin; }
    if (h.press && t.offer == OfferKnock) { cue = CueKnock; t.held = 0; done = ++t.knocks >= 3 && here && b.way[What] == KnockThrice; }
    if (h.press && t.offer == OfferCall) { cue = CueCall; done = here && b.way[What] == AnswerHorn; }
    if (t.offer != OfferKnock) t.knocks = 0;
    const float off = std::fabs(wrap(h.yaw - kAt[b.way[Where]].out));
    switch (b.way[What]) {                                           // the others need no hand, and nobody has to have told her
    case StandStill: t.held = here && h.speed < .15f && off < 75 ? t.held + dt : 0; done |= t.held > 45; break;
    case TurnBack: t.held = here && h.speed < .15f && std::fabs(wrap(h.face - kAt[b.way[Where]].out)) > 115 ? t.held + dt : (std::max)(0.f, t.held - 3 * dt); done |= t.held > 24; break;
    case WalkSlow:
        if (to > 42) t.ran = false;
        else if (h.speed > 2.6f) t.ran = true;                       // she has run: out again, and slowly
        t.held = here && to < 7 && !t.ran && h.speed < .15f ? t.held + dt : 0; done |= t.held > 4;
        break;
    default: break;
    }
    if (done) { t.wait = 0; t.held = 0; t.knocks = 0; }
    return cue;
}
inline void seen(Book& b, Course c, int minute) {                    // a new way among other people, and three days before anybody speaks of it
    b.last = uint8_t(c); if (b.seen < 250) ++b.seen;
    draw(b);
    b.again = minute + 3 * 1440; b.spare = 1;
}

// ---- kept among the flags of the errands: a game from before knows nothing of it and loses nothing
inline std::string pack(const Book& b) {
    char raw[sizeof(Book)]; std::memcpy(raw, &b, sizeof raw);
    std::string s = "sea1_"; char d[3];
    for (char c : raw) { std::snprintf(d, sizeof d, "%02x", unsigned(uint8_t(c))); s += d; }
    return s;
}
inline bool unpack(const std::string& s, Book& out) {
    if (s.size() != 5 + 2 * sizeof(Book) || s.compare(0, 5, "sea1_")) return false;
    uint8_t raw[sizeof(Book)];
    const auto digit = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; };
    for (size_t i = 0; i < sizeof raw; ++i) { const int a = digit(s[5 + 2 * i]), b = digit(s[6 + 2 * i]); if (a < 0 || b < 0) return false; raw[i] = uint8_t(a * 16 + b); }
    Book b; std::memcpy(static_cast<void*>(&b), raw, sizeof b);
    if (b.magic != Book{}.magic || b.last > Courses) return false;
    for (int p = 0; p < Pieces; ++p) if (b.way[p] >= kMany[p]) return false;
    for (const Keeper& k : b.keeper) if (k.piece >= Pieces || k.says >= kMany[k.piece]) return false;
    out = b; return true;
}
} }
