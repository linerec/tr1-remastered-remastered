// What happened in Kingsmere, whom it touched, and who will know of it when. See city_mind.h.
//
// A deed is seen and heard once, by those who are near. What it leaves in them is a trace of sixteen bytes that fades by
// itself. If it is worth telling, the hour at which word of it reaches everybody else is reckoned once, as one looks up
// trains with changes: both diaries say where two who know each other meet next. After that it costs nothing.
//
// The rules of remembering are Westborough's (town_memory.h): seen, heard and told stay apart, and who told it is kept.
#include "city_mind_in.h"
#include "city_will.h"
#include "city_world.h"
#include "city_focus.h"
#include "city_last_train.h"
#include "city_brawl.h" // BRAWL

#include <cstring>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "almanac.h"
#include "town_memory.h"
#include "year_air.h"

namespace trmod { namespace minds {
namespace in {
struct Spoken { const wchar_t *en, *ko, *formal; };         // formal: null, the same
struct DeedRow {
    const char* name;
    uint8_t see, hear, size, news;                          // metres; as it usually is; 0 nobody tells .. 3 the whole town
    bool vivid;
    uint8_t group;
    Pair feel[3][3];                                        // to whom it is done, who sees it, who is told
    int8_t bond[3][kScales];                                // the same three; in the order of Scale
    Said line[4];
    Spoken face[8];                                         // to her face: six, a child's; and what it is called as a reason
};
#include "minds_deeds.inl"
static_assert(sizeof kDeed / sizeof *kDeed == DeedKinds, "minds_deeds.txt has a row for every DeedKind, in order");

namespace {
constexpr int kRing = 512, kNewsRooms = 24, kWords = 300, kBonds = 1024, kPromises = 64, kLedger = 256;
constexpr float kM = 434;
struct Row { uint32_t number = 0; Deed d = {}; };
struct Word { uint16_t who, from; uint32_t when; uint16_t pad; uint8_t hops, twist; };       // minutes, eight to the minute
static_assert(sizeof(Word) == 12, "a word that arrives is twelve bytes");
struct Room { uint32_t deed = 0; uint16_t many = 0, pad = 0; Word word[kWords]; };
struct Kept { uint16_t who, talks; uint32_t last; int8_t v[kScales]; uint16_t first, pad; };                 // last: minutes; first: the day they met
static_assert(sizeof(Kept) == 20, "what she and one of them are to each other");

std::vector<Delta> trace;                                   // a ring
std::vector<uint16_t> head_, bond_at;                       // by citizen: his latest trace and his bond, + 1
uint32_t next_trace = 0, last_deed = 0;
std::vector<Row> ring;
std::vector<Room> room;
std::vector<uint32_t> chain;
uint32_t generation=0;
std::vector<uint32_t> told;                                 // by citizen: in which rooms there is a word for him
std::vector<Kept> kept;
int nkept = 0;
// What they did for themselves in the street: one line for each, the last thing.
struct Eased { uint16_t who = 0xFFFF; uint8_t need[2] = {}; int8_t much[2] = {}; uint16_t pad = 0; uint32_t when = 0; };
constexpr int kEased = 768;
Eased eased[kEased];
uint32_t neased = 0;
std::vector<uint16_t> eased_at;
Promise_ promise[kPromises];
int npromise = 0;
Ledger book_[kLedger];
int nledger = 0;
struct Learned { uint16_t a, b; uint8_t rel, pad; };          // what Lara has been told of two of them
constexpr int kLearned = 256;
Learned learned[kLearned];
int nlearned = 0;
std::vector<uint8_t> written;                               // by citizen: something of his stands in the ledger

float lasts_(const Person& p, int what) {
    switch (what) {
    case Joy: return 7;
    case Anger: return 5 + 31 * smooth((float(p.agg) - float(p.pat) - .5f * float(p.war - 50) + 6) / 46);       // some carry it for days
    case Fear: return 3.f + .06f * p.wor;
    case Sorrow: return 36;
    case Shame: return 8 + .1f * p.pri;
    case Pride: return 18;
    case Fondness: return 44;
    case Surprise: return .1f;
    case Feelings + Food: return 4;
    case Feelings + Rest: return 9;
    case Feelings + Toilet: return 1;
    case Feelings + Money: return 72;
    case Feelings + Safety: return 14;
    default: return 5;
    }
}
float temper(const Person& p, int feeling) {
    switch (feeling) {
    case Anger: return (.5f + .01f * p.agg) * (1.2f - .004f * p.pat) * (p.age < 13 ? .7f : 1.f);
    case Fear: return (1.4f - .008f * p.cou) * (p.age < 13 ? .55f : p.age > 70 ? 1.15f : 1.f);
    case Sorrow: case Fondness: return .5f + .01f * p.war;
    case Joy: return .6f + .008f * p.hum;
    case Shame: case Pride: return .5f + .01f * p.pri;
    default: return 1;
    }
}
uint32_t number_of(uint16_t low) { uint32_t n = (last_deed & ~0xFFFFu) | low; if (n > last_deed) n -= 0x10000; return n; }
// The ring comes round after five hundred deeds; who was killed is not forgotten with the rest.
constexpr int kLost = 64;
Row pinned[kLost];
int npinned = 0;
const Row* row_of(uint32_t n) {
    const Row& r = ring[n % kRing];
    if (n && r.number == n) return &r;
    for (int i = 0; i < npinned; ++i) if (n && pinned[i].number == n) return pinned + i;
    return nullptr;
}
uint32_t clock_of(double minute) { return uint32_t((std::max)(0., minute) * 8); }      // never later than it was

void drop(uint32_t slot) {                                  // the ring comes round: the oldest trace of its owner goes
    Delta& d = trace[slot];
    if (!d.depth) return;
    uint16_t* at = &head_[d.who];
    while (*at && *at != slot + 1) at = &trace[*at - 1].next;
    if (*at) *at = 0;                                       // all before it are older still, and overwritten before it
    d.depth = 0;
}
void leave(uint32_t who, uint32_t deed, double minute, Pair a, Pair b, uint8_t source, float depth) {
    if (who >= head_.size() || (!a.much && !b.much && source != ToldBy)) return;
    const uint32_t slot = next_trace++ % kDeltas;
    drop(slot);
    trace[slot] = {uint16_t(who), uint16_t(deed), clock_of(minute), {a.feel, b.feel}, {a.much, b.much}, source, uint8_t(clamp(depth, 1.f, 100.f)), head_[who]};
    head_[who] = uint16_t(slot + 1);
}
// How much one of his own the other is, 0..1. Warmth is modest as everything is: a good marriage stands at sixty.
float own_of(int close) { return clamp((float(close) - 6) / 54, 0.f, 1.f); }
const Tie* tie_between(uint32_t a, uint32_t b) {
    const Tie* t = nullptr;
    const int n = ties(a, &t);
    for (int i = 0; i < n; ++i) if (t[i].who == b) return t + i;
    return nullptr;
}
bool hard(uint8_t group) { return group == G_push || group == G_scare || group == G_crash || group == G_hurt || group == G_death || group == G_row || group == G_steal || group == G_splash; }

void start_of(uint32_t c, const Person& p, double minute, float* v);
// What a deed is to somebody: his part in it, how near, his temper, and what the two are to him.
int appraise(uint32_t c, const Person& p, const Deed& d, int part, float near_, float* out) {
    const DeedRow& r = kDeed[d.kind];
    const float size = clamp(d.size ? float(d.size) / float((std::max)(int(r.size), 1)) : 1.f, .3f, 2.f);
    for (int i = 0; i < Feelings; ++i) out[i] = 0;
    for (const Pair& q : r.feel[part]) if (q.much) out[q.feel] += float(q.much) * size * near_ * temper(p, q.feel);
    if (part && d.to != kNobody && d.to != kLara && as_citizen(d.to) != c) {
        if (const Tie* t = tie_between(c, as_citizen(d.to))) {
            const float k = (t->close > 0 ? 90 * own_of(t->close) : 1.8f * float(t->close)) * near_ * (part == 2 ? .6f : 1.f);
            if (hard(r.group)) {
                if (k > 0) { out[Anger] += .34f * k * temper(p, Anger); out[Fear] += .16f * k; out[Sorrow] += .22f * k; }
                else out[Joy] -= .30f * k;                  // serves him right
            } else if (r.group == G_kind) { if (k > 0) out[Fondness] += .22f * k; else out[Anger] -= .16f * k; }
            else if (r.group == G_sad && k > 0) out[Sorrow] += .30f * k;
            const citizens::Stance s = g.world.book->stance(c, as_citizen(d.to), citizens::day_of_year(int(d.minute / 1440)));
            if (hard(r.group)) {
                out[Anger] += .12f * float(s.g[citizens::GRespect]) * near_ * (k > 0);          // one does not do that to him of all people
                if (k <= 0) out[Joy] += .10f * float(s.g[citizens::GEnvy] + s.g[citizens::GFear]) * near_;
                if (k <= 0 && float(s.g[citizens::GEnvy]) > 30) out[Shame] += 8 * near_;        // and is ashamed that he is not sorry
            } else if (r.group == G_kind && float(s.g[citizens::GEnvy]) > 24) { out[Anger] += .14f * float(s.g[citizens::GEnvy]) * near_; out[Joy] *= .6f; }
        }
    }
    if (part && d.who != kNobody && d.who != kLara && as_citizen(d.who) != c && hard(r.group))
        if (const Tie* t = tie_between(c, as_citizen(d.who))) {
            const citizens::Stance s = g.world.book->stance(c, as_citizen(d.who), citizens::day_of_year(int(d.minute / 1440)));
            if (t->close > 0) { out[Shame] += .30f * float(t->close) * near_; out[Anger] *= 1 - .004f * float(t->close); }
            else out[Anger] *= 1 - .006f * float(t->close);                 // one always knew he was like that
            out[Fear] += .22f * float(s.g[citizens::GFear]) * near_;
            if (s.g[citizens::GFear] > 40) out[Anger] *= .6f;               // it stays in his pocket
            if (s.g[citizens::GAdmiration] > 45) out[Sorrow] += .16f * float(s.g[citizens::GAdmiration]) * near_;
        }
    if (part && d.who == kLara && d.to != as_who(c)) {
        float s_[kScales];
        start_of(c, p, d.minute, s_);
        const float fan = s_[ScAdmiration] / 100, envy = s_[ScEnvy] / 100;
        const Tie* t = d.to != kNobody && d.to != kLara ? tie_between(c, as_citizen(d.to)) : nullptr;
        const float own = t ? own_of(t->close) : 0.f;
        if (hard(r.group)) {
            out[Anger] *= 1 - .35f * fan * (1 - own);       // he looks for a reason first
            if (own > .3f) { out[Anger] += 38 * fan * own * near_; out[Sorrow] += 26 * fan * own * near_; }                 // of all people, she
            out[Anger] += 10 * envy * near_;                // he has always said so
        } else if (r.group == G_kind || r.group == G_fun) { out[Joy] += 9 * fan * near_; out[Anger] += 7 * envy * near_; }
    }
    float most = 0;
    for (int i = 0; i < Feelings; ++i) { out[i] = clamp(out[i], 0.f, 100.f); if (i != Surprise || part != 2) most = (std::max)(most, out[i]); }
    if (p.age < 13) out[Fear] = (std::min)(out[Fear], 34.f);                // children are startled, not frightened
    return int(most + .5f);
}
void feel(uint32_t c, uint32_t number, const Deed& d, int part, float near_, uint8_t source) {
    const Person p = person(c);
    if (p.age < 2) return;
    // The second time weighs with the first, but not as much again; what adds up is that it was swallowed.
    if (hard(kDeed[d.kind].group)) {
        Felt was;
        traces(c, p, d.minute, was);
        if (was.times >= 1) near_ *= .55f;
    }
    float f[Feelings];
    const int most = appraise(c, p, d, part, near_, f);
    if (most < 4) return;
    Pair best[4] = {};
    for (Pair& b : best) {
        int k = 0;
        for (int i = 1; i < Feelings; ++i) if (f[i] > f[k]) k = i;
        if (f[k] < 3) break;
        b = {uint8_t(k), int8_t(f[k] + .5f)};
        f[k] = 0;
    }
    leave(c, number, d.minute, best[0], best[1], source, float(most));
    if (best[2].much > 7) leave(c, number, d.minute, best[2], best[3], source, float(most));
}

// ---- word of it. Where somebody is on a day while he is up and may be spoken to.
struct Stay { float from, to; uint16_t place; bool home; };
int stays(uint32_t c, int day, Stay* out) {
    walkers::Line l[24];
    const int n = lines(c, day, l, 24);
    const Person p = person(c);
    int m = 0;
    for (int i = 0; i < n; ++i) {
        float a = i ? arrival(p, c, l, i) : 4.f, b = i + 1 < n ? l[i + 1].from : 28.f;
        const bool home = l[i].place == l[0].place;
        if (home) { a = (std::max)(a, 7.2f); b = (std::min)(b, p.age < 13 ? 20.f : 22.6f); }
        if (b - a > .1f) out[m++] = {a, b, l[i].place, home};
    }
    return m;
}
struct Wave {                                               // one run: the earliest hour for everybody, nearest hour first
    struct Item { uint32_t when; uint16_t who, from; uint8_t hops, twist; };
    bool on = false;
    uint32_t deed = 0;
    int slot = 0;
    std::vector<Item> heap;
    std::vector<uint8_t> done;                              // by citizen: 1 he knows
} wave;
constexpr int kWaiting = 8;
uint32_t waiting[kWaiting] = {};                            // deeds whose word has not set out yet
int nwaiting = 0;
bool later(const Wave::Item& a, const Wave::Item& b) { return a.when != b.when ? a.when > b.when : a.who > b.who; }

uint8_t grown(uint32_t deed, uint32_t a, uint32_t b, const Person& p, uint8_t kind, uint8_t hops, uint8_t twist) {
    if (share(dice(deed, a), b) > .15f + .0025f * float(66 - int(p.tru)) + .05f * hops) return twist;
    const uint32_t r = dice(dice(deed, b), a);
    static const uint8_t next[4][2] = {{1, 2}, {1, 3}, {2, 3}, {3, 3}};
    const uint8_t t = next[twist][r & 3 ? 0 : 1];
    return kDeed[kind].line[t].en ? t : twist;
}
void tell_on(const Wave::Item& now_, const Deed& d) {       // he knows it since now_.when: whom does he tell, and when
    const uint32_t a = now_.who;
    const DeedRow& r = kDeed[d.kind];
    const Person p = person(a);
    if (p.age < 4 || now_.hops >= (r.news == 1 ? 3 : r.news == 2 ? 5 : 6)) return;
    const Tie* t = nullptr;
    const int n = ties(a, &t);
    float hour = 0;
    const int first = day_of(double(now_.when) / 8, hour);
    Stay mine[7][24], his[24];
    int many[7];
    for (int& k : many) k = -1;
    const float size = float(d.size ? d.size : r.size);
    for (int i = 0; i < n; ++i) {
        const uint32_t b = t[i].who;
        if (wave.done[b] || t[i].close < 0 || (r.news == 1 && t[i].close < 36)) continue;
        const Person q = person(b);
        if (q.age < 4) continue;
        float p_ = .06f + .0062f * float(t[i].close) + .0038f * float(p.tal) + .0028f * size + (r.news == 3 ? .16f : 0.f) + (now_.hops ? 0.f : .10f) - .05f * now_.hops;
        p_ *= r.news == 1 ? .5f : r.news == 2 ? .20f + .008f * size : 1.f;                  // a shove is not a shipwreck
        if (t[i].kind == TKeeper) p_ += .10f;               // one tells it over the counter, and the bar hears everything
        if (t[i].kind == TNext) p_ *= .55f;
        if (p.age < 16 && q.age >= 16 && t[i].kind != TParent && t[i].kind != TMate) p_ *= .3f;
        if (p.age >= 16 && q.age < 13) p_ *= .25f;
        for (int k = 0; k < 7; ++k) {
            if (share(dice(wave.deed, a), dice(b, uint32_t(first + k))) > p_ * std::exp(-.22f * float(k))) continue;
            if (many[k] < 0) many[k] = stays(a, first + k, mine[k]);
            const int m = stays(b, first + k, his);
            const float from = k ? 4.f : hour + .12f;
            float best = 99, len = 0;
            for (int x = 0; x < many[k]; ++x)
                for (int y = 0; y < m; ++y) {
                    const Stay &u = mine[k][x], &v = his[y];
                    if (u.place != v.place && !(t[i].kind == TNext && u.home && v.home)) continue;
                    const float s = (std::max)((std::max)(u.from, v.from), from), e = (std::min)(u.to, v.to);
                    if (e - s > .08f && s < best) { best = s; len = e - s; }
                }
            // Those who live apart ring each other up of an evening.
            if (best > 90 && k < 3 && t[i].close > 38 && (t[i].kind == TParent || t[i].kind == TChild || t[i].kind == TSibling || t[i].kind == TFriend)) {
                const float s = (std::max)(18.6f, from);
                if (s < 21.4f) { best = s; len = 21.5f - s; }
            }
            if (best > 90) continue;
            const float at = best + (std::min)(len, 1.6f) * (.05f + .7f * share(dice(b, a), wave.deed));
            const uint32_t when = clock_of((first + k) * 1440. + at * 60.);
            if (when > now_.when && wave.heap.size() < 6000) {
                wave.heap.push_back({when, uint16_t(b), uint16_t(a), uint8_t(now_.hops + 1), grown(wave.deed, a, b, p, d.kind, now_.hops, now_.twist)});
                std::push_heap(wave.heap.begin(), wave.heap.end(), later);
            }
            break;
        }
    }
}
bool begin_wave() {
    while (nwaiting && !wave.on) {
        const uint32_t n = waiting[0];
        std::memmove(waiting, waiting + 1, sizeof(uint32_t) * size_t(--nwaiting));
        const Row* r = row_of(n);
        if (!r) continue;
        // A room for it: an empty one, or that of the smallest old news.
        int best = 0;
        float least = 1e30f;
        for (int i = 0; i < kNewsRooms; ++i) {
            const Row* o = row_of(room[i].deed);
            const float worth = o ? float(kDeed[o->d.kind].size) + 40 * float(kDeed[o->d.kind].news) - .02f * float(r->d.minute - o->d.minute) : -1.f;
            if (worth < least) { least = worth; best = i; }
        }
        for (int i = 0; i < room[best].many; ++i) told[room[best].word[i].who] &= ~(1u << best);
        room[best].deed = n;
        room[best].many = 0;
        wave.on = true;
        wave.deed = n;
        wave.slot = best;
        wave.heap.clear();
        std::fill(wave.done.begin(), wave.done.end(), uint8_t(0));
        // Those who were there set it going.
        const auto starts = [&](uint32_t c) {
            if (wave.done[c]) return;
            wave.done[c] = 1;
            wave.heap.push_back({clock_of(r->d.minute), uint16_t(c), uint16_t(c), 0, 0});
        };
        if (r->d.to != kNobody && r->d.to != kLara && as_citizen(r->d.to) < wave.done.size() && kDeed[r->d.kind].news) starts(as_citizen(r->d.to));
        for (const Delta& t : trace) if (t.depth && number_of(t.deed) == n && t.source == Saw) starts(t.who);
        std::make_heap(wave.heap.begin(), wave.heap.end(), later);
    }
    return wave.on;
}
void run_wave(int people) {
    if (!begin_wave()) return;
    const Row* r = row_of(wave.deed);
    Room& o = room[size_t(wave.slot)];
    while (people > 0) {
        // How many care to know it: a shove is worth a street, a shot the town.
        const float size = r ? float(r->d.size) : 0.f;
        const int news = r ? kDeed[r->d.kind].news : 0, most = news == 1 ? int(30 + 1.6f * size) : news == 2 ? int(50 + 3.2f * size) : kWords;
        if (!r || wave.heap.empty() || o.many >= (std::min)(most, kWords)) { wave.on = false; return; }
        std::pop_heap(wave.heap.begin(), wave.heap.end(), later);
        const Wave::Item i = wave.heap.back();
        wave.heap.pop_back();
        if (i.hops) {
            if (wave.done[i.who]) continue;                 // somebody was quicker
            wave.done[i.who] = 1;
            o.word[o.many++] = {i.who, i.from, i.when, 0, i.hops, i.twist};
            told[i.who] |= 1u << wave.slot;
        }
        if (double(i.when) / 8 > r->d.minute + 9 * 1440) continue;          // by then nobody tells it any more
        tell_on(i, r->d);
        --people;
    }
}
const Word* word_in(int slot, uint32_t c) {
    const Room& r = room[size_t(slot)];
    for (int i = 0; i < r.many; ++i) if (r.word[i].who == c) return r.word + i;
    return nullptr;
}

Kept* kept_of(uint32_t c, bool make);
float faded(float v, double days);
#include "city_mind_gone.inl"
#include "city_mind_bond.inl"

// ---- those within doors who hear it: asked a few at a time, as they were at that minute
struct Sweep { uint32_t deed = 0, at = 0; int left = 0; } sweep;
void run_sweep(int people) {
    const Row* r = sweep.left > 0 ? row_of(sweep.deed) : nullptr;
    if (!r) { sweep.left = 0; return; }
    const auto& places = g.world.net->places;
    float hour = 0;
    const int day = day_of(r->d.minute, hour);
    const float reach = float(kDeed[r->d.kind].hear) * kM * .7f;            // walls
    for (; people > 0 && sweep.left > 0; --people, ++sweep.at) {
        if (sweep.at >= uint32_t(g.world.book->citizens())) { sweep.left = 0; return; }
        const uint32_t c = sweep.at;
        // Most of them are nowhere near: the home first, which costs nothing.
        walkers::Line l[24];
        const int n = lines(c, day, l, 24);
        int k = 0;
        while (k + 1 < n && l[k + 1].from <= hour) ++k;
        if (!n || l[k].place >= places.n) continue;
        const float x = places[l[k].place].x - r->d.x, z = places[l[k].place].z - r->d.z, d = std::hypot(x, z);
        if (d > reach || slot_of(c) >= 0 || share(c, sweep.deed) > .6f) continue;
        if (hour > 23 || hour < 7) { const Digest& q = digest(c, day); if (hour > q.bed || hour < q.wake) if (kDeed[r->d.kind].hear < 80) continue; }
        feel(c, sweep.deed, r->d, 2, .8f * (1 - .5f * d / reach), HeardIt);
        --sweep.left;
    }
}

Kept* kept_of(uint32_t c, bool make) {
    if (c >= bond_at.size()) return nullptr;
    if (bond_at[c]) return &kept[size_t(bond_at[c] - 1)];
    if (!make) return nullptr;
    int slot = nkept;
    if (nkept < kBonds) ++nkept;
    else {                                                  // whoever means least, longest ago
        float least = 1e30f;
        for (int i = 0; i < kBonds; ++i) {
            float w = float(kept[size_t(i)].last) / 1440 + 2.f * kept[size_t(i)].talks;
            for (int8_t v : kept[size_t(i)].v) w += float(v < 0 ? -v : v);
            if (w < least) { least = w; slot = i; }
        }
        bond_at[kept[size_t(slot)].who] = 0;
    }
    kept[size_t(slot)] = Kept();
    kept[size_t(slot)].who = uint16_t(c);
    bond_at[c] = uint16_t(slot + 1);
    return &kept[size_t(slot)];
}
float faded(float v, double days) {                         // Westborough's: a point a day back to nought
    const float d = float((std::max)(0., days));
    return v > 0 ? (std::max)(0.f, v - d) : (std::min)(0.f, v + d);
}
}

void traces(uint32_t c, const Person& p, double minute, Felt& out) {
    out = Felt();
    if (c >= head_.size()) return;
    const auto count = [&](const Pair* q, int n, float w, double age, uint32_t deed) {
        for (int i = 0; i < n; ++i) {
            if (!q[i].much) continue;
            const float v = float(q[i].much) * w * std::exp(-float(age) / 60 / lasts_(p, q[i].feel));
            out.add[q[i].feel] += v;
            if (q[i].feel < Feelings && v > out.most[q[i].feel]) { out.most[q[i].feel] = v; out.by[q[i].feel] = deed & 0x0FFFFFFFu; }
        }
    };
    for (uint16_t at = head_[c]; at; at = trace[at - 1u].next) {
        const Delta& d = trace[at - 1u];
        const double age = minute - double(d.when) / 8;
        if (age < 0) continue;
        const Pair q[2] = {{d.what[0], d.much[0]}, {d.what[1], d.much[1]}};
        count(q, 2, 1, age, number_of(d.deed));
        if (age < 200 && d.source <= HeardIt) if (const Row* r = row_of(number_of(d.deed))) if (hard(kDeed[r->d.kind].group) && !(at != head_[c] && trace[head_[c] - 1u].deed == d.deed)) out.times += r->d.to == as_who(c) ? 1.f : .25f;
    }
    if (eased_at[c]) {
        const Eased& q = eased[eased_at[c] - 1u];
        const double hours = (minute - double(q.when) / 8) / 60;
        if (hours >= 0) for (int i = 0; i < 2; ++i) out.add[Feelings + q.need[i]] += float(q.much[i]) * float(std::exp(-hours / 2.6));
    }
    Told t[kTold];
    for (int s = 0, n = told_of(c, p, minute, t); s < n; ++s) {
        float f[Feelings];
        appraise(c, p, *t[s].d, 2, weight_of(t[s]), f);
        for (int i = 0; i < Feelings; ++i) { const Pair q = {uint8_t(i), int8_t(f[i])}; count(&q, 1, 1, minute - t[s].when, t[s].deed); }
    }
    if (struck_[c] & 2) mourn(c, p, minute, out);
    for (float& v : out.add) v = clamp(v, -100.f, 100.f);
}
float lasts(const Person& p, int what) { return lasts_(p, what); }
void gauges(uint32_t c, double minute, float* v, float* from) { reckon(c, person(c), minute, v, from); }
bool is_gone(uint32_t c, double minute) { const Lost* l = nlost ? lost_of(c) : nullptr; return l && minute >= double(l->when) / 8; }
int altered_on(uint32_t c, int day, walkers::Line* l, int n, int most) { return (nlost || nlaid) && c < struck_.size() && struck_[c] ? alter_day(c, day, l, n, most) : n; }
Outcome outcome_by(uint32_t c, uint32_t which, int day) {
    if (c >= written.size() || !written[c]) return Open_;
    for (int i = 0; i < nledger; ++i) { float h = 0; if (book_[i].citizen == c && book_[i].matter == which && day_of(book_[i].minute, h) < day) return Outcome(book_[i].outcome); }
    return Open_;
}
void ease_need(uint32_t c, double minute, uint8_t need, int8_t much, uint8_t other, int8_t too) {
    if (c >= eased_at.size()) return;
    uint32_t k = eased_at[c];
    if (!k) {
        k = neased++ % kEased + 1;
        if (eased[k - 1].who < eased_at.size()) eased_at[eased[k - 1].who] = 0;
        eased_at[c] = uint16_t(k);
    }
    eased[k - 1] = {uint16_t(c), {need, other}, {much, too}, 0, clock_of(minute)};
}

#include "city_mind_day.inl"
double settled_at = -1e18;                                  // what she did before that the police have dealt with
float settled_to = 1;
// One drive is one thing. Whoever goes through the town as if nobody lived there nearly runs down a dozen people in a minute, and nobody
// remembers that by names: from the third on it is the drive that is seen, told and printed. Only who had to jump himself keeps that as well.
struct Spree { uint32_t head = 0, first[4] = {}; int n = 0; double last = -1e9; float x = 0, z = 0; } spree[2];      // on wheels, on foot
} } }
#include "last_train_news.inl"
namespace trmod { namespace minds { namespace in {
void news_open() {
    will::gifts()={};
    trace.assign(kDeltas, Delta());
    ring.assign(kRing, Row());
    room.assign(kNewsRooms, Room());
    kept.assign(kBonds, Kept());
    const size_t n = size_t(g.world.book->citizens());
    lasttrain::begin(unsigned(n));
    head_.assign(n, 0);
    bond_at.assign(n, 0);
    told.assign(n, 0);
    road_.assign(n, 0);
    struck_.assign(n, 0);
    nlost = npinned = nlearned = nlaid = 0;
    settled_at = -1e18;
    settled_to = 1;
    naired = 0;
    written.assign(n, 0);
    eased_at.assign(n, 0);
    for (Eased& q : eased) q = Eased();
    neased = 0;
    wave = Wave();
    wave.done.assign(n, 0);
    chain.assign(n,0);
    wave.heap.reserve(6100);
    next_trace = last_deed = 0;
    nkept = npromise = nledger = nwaiting = 0;
    for (Spree& q : spree) q = Spree();
    sweep = Sweep();
    boil_day = -1 << 30;
    nboil = next_boil = 0;
}
bool boils = true;
// A conversation on the spot arrives ahead of the scheduled retelling. Word::pad was
// always zero in old saves. The low byte is her answer, the high byte marks direct speech.
void pass_word(uint32_t number,uint32_t c,uint32_t from,int twist,int answer) {
    if (c>=told.size()) return;
    const uint32_t at=clock_of(g.now.minute);
    // A small in-person exchange can precede the pending wave or reach its limit.
    // Re-use the last future entry only if there is no free one.
    for (int s=0;s<kNewsRooms;++s) {
        Room& r=room[s];
        if (r.deed!=number) continue;
        int j=0;
        while (j<r.many && r.word[j].who!=c) ++j;
        if (j==kWords) {
            do { --j; } while(j>=0 && r.word[j].when<=at);
            if(j<0) return;
            told[r.word[j].who]&=~(1u<<s);
        }
        if (j==r.many) ++r.many;
        else if (r.word[j].when<=at && !answer && !twist) return;
        if(twist && from==c && r.word[j].who==c && r.word[j].when<=at) from=r.word[j].from;
        r.word[j]={uint16_t(c),uint16_t(from<told.size()?from:c),at,uint16_t(answer?256+answer:0),1,uint8_t(twist)};
        told[c]|=1u<<s;
        if (wave.on && wave.deed==number) {
            wave.done[c]=1;
            for (auto& w:wave.heap) if (w.from==c && w.when>at) w.twist=uint8_t(twist);
        }
        // Later links in the same chain, in order of arrival. Never rewrite an eyewitness.
        // The wave is ordered by arrival. A generation stamp avoids scanning the whole
        // room for each link. The arrays are sized once when minds opens.
        if(answer || twist) {
            ++generation;
            if(!generation) {std::fill(chain.begin(),chain.end(),0u);++generation;}
            chain[c]=generation;
            for(int i=0;i<r.many;++i) {
                Word& w=r.word[i];
                if(w.when<=at || (w.pad&256) || chain[w.from]!=generation) continue;
                w.twist=uint8_t(twist);w.pad=uint16_t(answer);chain[w.who]=generation;
            }
        }
        return;
    }
}
void news_step(const Now& n) {
    lasttrain::step(int(n.minute));
    run_wave(2);
    boil_step(n.minute);
    if (sweep.left > 0) run_sweep(140);
    // She said she would come back.
    for (int i = 0; i < npromise; ++i) {
        Promise_& q = promise[i];
        if (n.minute < q.due + 300 || q.kept) continue;     // he waits an evening
        Deed d = {kLara, as_who(q.citizen), PromiseBroken, 0, 0, q.due + 240, 0};
        promise[i--] = promise[--npromise];
        deed(d);
    }
    // A date that goes by: he had spoken to her of it, or might have, and nobody did anything.
    if (nkept) {
        static uint32_t at = 0;
        const Kept& k = kept[at++ % uint32_t(nkept)];
        const Stage* s = nullptr;
        const int many = k.talks ? stages(k.who, &s) : 0;
        float h = 0;
        const int day = day_of(n.minute, h), doy = citizens::day_of_year(day);
        for (int i = 1; i < many; ++i) {
            const uint32_t which = s[i].mood >> 4;
            if (int(s[i].day) != doy || !(s[i - 1].key >> 15) || uint32_t(s[i - 1].mood >> 4) != which || float(k.last) < float(n.minute) - 30 * 1440) continue;
            if (outcome(k.who, which) == Open_) consequence(k.who, which, n.minute, NotHelped);
        }
    }
    st.news = 0;
    for (const Room& r : room) st.news += r.many;
    st.traces = int((std::min)(next_trace, uint32_t(kDeltas)));
}
size_t news_bytes() {
    return trace.size() * sizeof(Delta) + ring.size() * sizeof(Row) + room.size() * sizeof(Room) + kept.size() * sizeof(Kept) + head_.size() * 2 + bond_at.size() * 2 +
           told.size() * 4 + road_.size() * 4 + wave.done.size() + chain.size() * sizeof(uint32_t) + wave.heap.capacity() * sizeof(Wave::Item) + sizeof promise + sizeof book_ + sizeof eased + eased_at.size() * 2 +
           lasttrain::known.capacity() * sizeof(lasttrain::WordOfMouth);
}
void sees_late(uint32_t c, uint32_t number) { if (const Row* r = row_of(number)) if (c < head_.size()) feel(c, number, r->d, 1, .42f, Saw); }
bool is_grave(uint8_t group) { return group == G_hurt || group == G_death || group == G_steal; }
uint8_t event_size(uint8_t kind) {return kind<DeedKinds?kDeed[kind].size:0;}
uint8_t group_of(uint8_t kind) { return kind < DeedKinds ? kDeed[kind].group : 0; }
}

using namespace in;
namespace {
bool knows_it(uint32_t c, uint32_t number) { for (uint16_t at = head_[c]; at; at = trace[at - 1u].next) if (number_of(trace[at - 1u].deed) == number) return true; return false; }
// Who sees it and who only hears it. again: it is still the same thing, and whoever knows it already only turns his head once more.
int seen_by(uint32_t n, const Deed& d, uint32_t target, uint32_t doer, bool again) {
    const DeedRow& r = kDeed[d.kind];
    int saw = 0;
    brawl::eyes = 0; // BRAWL
    if (!(r.see || r.hear) || !g.world.folk) return 0;
    const int where = zone_of(d);
    const auto air = g.now;
    const float loud = float(r.hear) * kM * clamp(d.size / float(r.size), .5f, 1.6f);
    float far_ = float(r.see) * kM * (1 - .5f * air.dark);
    if (air.fog > .004f) far_ = (std::min)(far_, year::sees(air.fog) * kM);
    for (int i = 0; i < bodies(); ++i) {
        const auto& w = body(i);
        if (w.doing == walkers::Away || w.id == target || w.id == doer) continue;
        const float dx = d.x - w.now.x, dz = d.z - w.now.z, l = std::hypot(dx, dz);
        const bool wall = zone(i) != where;              // through it only what is loud, and nobody sees it
        if (wall ? l > loud * .4f || r.hear < 30 : l > far_ && l > loud) continue;
        const bool faces = l < 4 * kM || dx * std::sin(w.now.yaw) + dz * std::cos(w.now.yaw) > -.34f * l;
        bool eyes = !wall && l < far_ && (faces || l < loud);        // a noise turns heads
        if (eyes && where < 0) {
            const float a[3] = {w.now.x, w.now.y + 640, w.now.z}, b[3] = {d.x, w.now.y + 500, d.z};
            eyes = g.world.wall ? !g.world.wall(a, b) : g.world.net->sees(w.now.x, w.now.z, d.x, d.z);
        }
        if (!eyes && l > loud) continue;
        const float reach = eyes ? far_ : loud, near_ = (1 - .55f * l / reach) * (eyes ? 1.f : .5f);
        saw += eyes;
        if (!again || !knows_it(w.id, n)) feel(w.id, n, d, 1, near_, eyes ? Saw : HeardIt);
        else if (l > 15 * kM) continue;
        react(i, r.group, eyes ? 1 : 2, n, d, l / kM);
    }
    brawl::eyes = saw; // BRAWL
    return saw;
}
// Which of them belong together (one_thing() below).
Spree* spree_for(const Deed& d) {
    const int k = d.kind == NearMiss || d.kind == Crash || d.kind == OverPavement || d.kind == Splashed || d.kind == KnockedDown ? 0 : d.kind == Shove ? 1 : -1;
    if (k < 0 || d.who != kLara) return nullptr;
    Spree& q = spree[k];
    if (g.now.seconds - q.last > (k ? 25 : 75) || g.now.seconds < q.last || std::hypot(d.x - q.x, d.z - q.z) > (k ? 120 : 600) * kM || (q.head && !row_of(q.head))) q = Spree();
    q.last = g.now.seconds; q.x = d.x; q.z = d.z;
    ++q.n;
    return d.kind == KnockedDown ? nullptr : &q;            // that one stands by itself
}
void one_thing(Spree& q, const Deed& last) {
    Deed w = last;
    w.to = kNobody;
    w.kind = uint8_t(&q == spree ? WildDrive : Barged);
    w.size = kDeed[w.kind].size;
    q.head = ++last_deed;
    ring[q.head % kRing] = {q.head, w};
    street_event(q.head,w);
    const auto among = [&](uint32_t n) { for (uint32_t f : q.first) if (f && f == n) return true; return false; };
    // What the others have seen of the first ones was this.
    for (Delta& t_ : trace) if (t_.depth && among(number_of(t_.deed))) if (const Row* r = row_of(number_of(t_.deed)); r && r->d.to != as_who(t_.who)) t_.deed = uint16_t(q.head);
    int m = 0;
    for (int i = 0; i < nwaiting; ++i) if (!among(waiting[i])) waiting[m++] = waiting[i];
    nwaiting = m;
    if (wave.on && among(wave.deed)) wave.on = false;
    for (int i = 0; i < kNewsRooms; ++i) if (among(room[i].deed)) { for (int k = 0; k < room[i].many; ++k) told[room[i].word[k].who] &= ~(1u << i); room[i].many = 0; room[i].deed = 0; }
    air(q.head, w);
    seen_by(q.head, w, ~0u, ~0u, true);
    sweep = {q.head, 0, 40};
    if (nwaiting == kWaiting) --nwaiting;
    waiting[nwaiting++] = q.head;
    if (g.world.witness) g.world.witness(q.head, w);
}
}
void deed(const Deed& given) {
    if (!g.on || given.kind == NoDeed || given.kind >= DeedKinds) return;
    Deed d = given;
    const DeedRow& r = kDeed[d.kind];
    if (!d.size) d.size = r.size;
    const uint32_t n = ++last_deed;
    ring[n % kRing] = {n, d};
    const uint32_t target = d.to != kNobody && d.to != kLara ? as_citizen(d.to) : ~0u, doer = d.who != kNobody && d.who != kLara ? as_citizen(d.who) : ~0u;
    Spree* const q_ = spree_for(d);
    const bool part_of = q_ && q_->head;                    // more of the same
    if (!part_of) air(n, d);
    if (!part_of && (d.kind != KnockedDown || lies_there != ~0u)) street_event(n,d);
    if (target < head_.size()) { feel(target, n, d, 0, 1, Saw); if (const int s = slot_of(target); s >= 0) react(s, r.group, 0, n, d, 0); }
    if (part_of) {
        const Row* h = row_of(q_->head);
        Deed w = h->d;
        w.x = d.x; w.z = d.z; w.minute = d.minute;
        seen_by(q_->head, w, target, doer, true);
        if (g.world.witness) g.world.witness(n, d);
        return;
    }
    const int saw = seen_by(n, d, target, doer, false);
    if (d.who == kLara && target < head_.size() && (d.kind == Help || d.kind == Gift || d.kind == Returned || d.kind == Paid || d.kind == Rescue)) {
        const Digest& q = digest(target, [&] { float h = 0; return day_of(d.minute, h); }());
        if (q.many && q.pressure > 12) consequence(target, q.which, d.minute, Helped);           // it is what pressed him most
    }
    if (g.world.witness) g.world.witness(n, d);
    if (r.hear >= 40) sweep = {n, 0, 40};
    if (r.news && nwaiting < kWaiting && (saw || target < head_.size())) waiting[nwaiting++] = n;
    if (q_ && q_->n <= 4) {
        q_->first[q_->n - 1] = n;
        if (q_->n == (q_ == spree ? 3 : 4)) one_thing(*q_, d);
    }
}
uint32_t latest() { return last_deed; }
bool run_down(uint32_t c, uint32_t who, double minute, float x, float z) {
    if (!g.on || c >= struck_.size() || person(c).age < 18 || gone(c)) return false;
    lies_there = c;
    deed({who, as_who(c), KnockedDown, x, z, minute, 0});
    lies_there = ~0u;
    return laid_up(c, last_deed, minute);
}
bool deed_of(uint32_t n, Deed& out) {
    if (!g.on) return false;
    if (lasttrain::ours(n)) {
        const unsigned i = n - lasttrain::firstStory;
        out = {i < 3 ? as_who(lasttrain::owner(int(i))) : kNobody, kNobody, NoDeed, 0, 0,
               double(i < 3 ? lasttrain::book.start : lasttrain::book.given), 0};
        return true;
    }
    const Row* r = row_of(n);
    if (r) out = r->d;
    return r != nullptr;
}
namespace {
float worth_(const Deed& d, double minute) {                // to the police
    if (d.who != kLara || d.minute > minute) return 0;
    const float much = d.kind == Killed ? 1.3f : d.kind == Shot ? .34f : d.kind == KnockedDown ? .36f : d.kind == Theft ? .24f : d.kind == Fight ? .16f : d.kind == WildDrive ? .20f : d.kind == Chased ? .12f : d.kind == OverPavement ? .08f : d.kind == OnTheCar ? .03f : 0.f;
    return much > 0 ? much * (d.minute <= settled_at ? settled_to : 1.f) * float(std::exp(-(minute - d.minute) / 1440 / (d.kind == Killed ? 9. : 1.6))) : 0.f;
}
float good_(const Deed& d, double minute) {                 // what speaks for her
    if (d.who != kLara || d.minute > minute) return 0;
    const float much = d.kind == Rescue ? .16f : d.kind == Returned ? .07f : d.kind == Help ? .05f : d.kind == PickedUp ? .04f : d.kind == Gift ? .03f : d.kind == Coin ? .01f : 0.f;
    return much > 0 ? much * float(std::exp(-(minute - d.minute) / 1440 / 3)) : 0.f;
}
}
void pass(int minutes) {
    if (!g.on || minutes <= 0) return;
    const uint32_t by = uint32_t(minutes) * 8;
    const auto back = [&](uint32_t& when) { when = when > by ? when - by : 0; };
    for (Delta& d : trace) if (d.depth) back(d.when);
    for (Row& r : ring) if (r.number) r.d.minute -= minutes;
    for (int i = 0; i < npinned; ++i) pinned[i].d.minute -= minutes;
    for (Room& r : room) for (int i = 0; i < r.many; ++i) back(r.word[i].when);
    for (Aired& a : aired) { a.set -= minutes; a.paper -= minutes; }
    for (Eased& q : eased) back(q.when);
    for (Wave::Item& i : wave.heap) back(i.when);
    for (int i = 0; i < npromise; ++i) promise[i].due -= minutes;
    for (int i = 0; i < nlost; ++i) { fold_again(lost_[i]); back(lost_[i].when); }
    for (int i = next_boil; i < nboil; ++i) boil[i].at -= minutes;
    for (int i = 0; i < nlaid; ++i) { back(laid_[i].when); stale(laid_[i].who); }
    settled_at -= minutes;
}
static uint32_t last_asked_ = 0;                            // counts up when that must be reckoned afresh
float wanted(double minute) {
    if (!g.on) return 0;
    static double at = -1;                                  // asked by everybody in a step: once a minute is enough
    static uint32_t of = 0, asked = 0;
    static float was = 0;
    if (std::fabs(at - minute) < 1 && of == last_deed && asked == last_asked_) return was;
    asked = last_asked_;
    float w = 0, good = 0, drives = 0;                      // how she drives is worth a fine, however often; it is not worth a cell
    for (const Row& r : ring) if (r.number) { (r.d.kind == WildDrive || r.d.kind == OverPavement ? drives : w) += worth_(r.d, minute); good += good_(r.d, minute); }
    w += (std::min)(drives, .30f);
    for (int i = 0; i < npinned; ++i) if (ring[pinned[i].number % kRing].number != pinned[i].number) w += worth_(pinned[i].d, minute);
    at = minute;
    of = last_deed;
    return was = clamp((std::min)(w, 1.4f) - (std::min)(good, .3f), 0.f, 1.f);
}
void settled(double minute, float left) {
    settled_to = settled_at > -1e17 ? (std::min)(left, settled_to) : left;
    settled_at = minute;
    ++last_asked_;
}
bool laid_up(uint32_t c, uint32_t number, double minute) {
    if (!g.on || c >= struck_.size() || person(c).age < 18 || gone(c)) return false;
    if (nlaid == kLaid) { std::memmove(laid_, laid_ + 1, sizeof(LaidUp) * (kLaid - 1)); --nlaid; }
    laid_[nlaid++] = {uint16_t(c), uint16_t(1 + 2.99f * share(c, number)), clock_of(minute), number};
    struck_[c] |= 4;
    stale(c);
    return true;
}
uint32_t laid_up_now(double minute, uint32_t& number) {
    for (int i = nlaid; g.on && i-- > 0;) {
        const double since = minute - double(laid_[i].when) / 8;
        if (since >= 0 && since < 1440. * laid_[i].days + 600) { number = laid_[i].deed; return laid_[i].who; }
    }
    return kNobody;
}
uint32_t wanted_for(double minute) {
    uint32_t n = 0;
    float most = 0;
    for (const Row& r : ring) if (r.number && worth_(r.d, minute) > most) { most = worth_(r.d, minute); n = r.number; }
    for (int i = 0; i < npinned; ++i) if (worth_(pinned[i].d, minute) > most) { most = worth_(pinned[i].d, minute); n = pinned[i].number; }
    return n;
}
bool gone(uint32_t c) { return is_gone(c, g.now.minute); }
int altered(uint32_t c, walkers::Line* l, int n, int most) { float h = 0; return is_gone(c, g.now.minute) ? (std::min)(n, 1) : altered_on(c, day_of(g.now.minute, h), l, n, most); }
bool covered(uint32_t c) { const Lost* l = g.on ? lost_of(c) : nullptr; return l && (l->covered || g.now.minute - double(l->when) / 8 > 12); }
void cover(uint32_t c) { for (int i = 0; i < nlost; ++i) if (lost_[i].who == c) lost_[i].covered = 1; }
bool killed(uint32_t c, uint32_t who, double minute, float x, float z, uint8_t how) {
    if (!g.on || c >= struck_.size() || person(c).age < 18 || gone(c)) return false;
    deed({who, as_who(c), Killed, x, z, minute, 0});
    return bury(c, last_deed, row_of(last_deed)->d, how);
}
int dead(Dead* out, int most) {
    const int n = (std::min)(most, nlost);
    for (int i = 0; i < n; ++i) {
        const Lost& l = lost_[nlost - 1 - i];
        const Row* r = row_of(l.deed);
        const double minute = double(l.when) / 8;
        float h = 0;
        out[i] = {l.who, r ? r->d.who : kNobody, minute, (day_of(minute, h) + 5) * 1440. + 10.5 * 60, l.x, l.z, l.church == kNone_ ? -1 : int(l.church), l.how};
    }
    return n;
}
House house(int place, double minute) {
    for (int i = 0; i < nlost; ++i) {
        const Lost& l = lost_[i];
        const double days = (minute - double(l.when) / 8) / 1440;
        if (days < .06 || days > 6) continue;
        walkers::Line q[1];
        if (l.shop == place && (days > 4.8 || !anybody_else_at(l.shop, l.who))) return ShutWithACard;
        if (g.world.book->day(l.who, 1, q, 1) && q[0].place == place) return BlindsDown;
    }
    return AsEver;
}
const char* deed_name(uint8_t kind) { return kind < DeedKinds ? kDeed[kind].name : ""; }

int heard(uint32_t c, double minute, News* out, int most) {
    if (!g.on || c >= told.size() || most <= 0) return 0;
    int n = 0;
    const auto put = [&](const News& v) {
        int k = n < most ? n++ : most;
        for (; k > 0 && out[k - 1].when < v.when; --k) if (k < most) out[k] = out[k - 1];
        if (k < most) out[k] = v;
    };
    uint32_t last = 0;
    for (uint16_t at = head_[c]; at; at = trace[at - 1u].next) {
        const Delta& d = trace[at - 1u];
        const uint32_t id = number_of(d.deed);
        if (id == last || d.source > HeardIt || double(d.when) / 8 > minute) continue;
        last = id;
        put({id, as_who(c), double(d.when) / 8, 0, 0});
    }
    News train;
    if (lasttrain::news(c,int(minute),train)) put(train);
    Told t[kTold];
    for (int i = 0, m = told_of(c, person(c), minute, t); i < m; ++i) put({t[i].deed, t[i].from, t[i].when, t[i].hops, t[i].twist});
    return n;
}

Bond bond(uint32_t c) {
    Bond o = {0, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0};
    if (!g.on || c >= bond_at.size()) return o;
    if (const Kept* k = kept_of(c, false)) { o.talks = k->talks; if (k->talks) o.last = k->last; }
    float v[kScales], from[kScales];
    const Person p = person(c);
    reckon(c, p, g.now.minute, v, from);
    int8_t* const to[kScales] = {&o.trust, &o.liking, &o.respect, &o.fear, &o.debt, &o.admiration, &o.envy, &o.wariness};
    for (int i = 0; i < kScales; ++i) *to[i] = int8_t(v[i]);
    o.fame = exposure(c, p, g.now.minute);
    return o;
}

// By Westborough's rules: an ordinary thing a day, a strong one a week and longer if it is his kind of thing, then only
// the impression. The older it is the less it weighs; the mood it was made in calls it up.
int memories(uint32_t c, double minute, Memory* out, int most) {
    if (!g.on || c >= head_.size() || most <= 0) return 0;
    const Person p = person(c);
    neighbours::Interests likes;
    likes.courage = p.cou; likes.aggression = p.agg; likes.warmth = p.war;
    likes.focus = p.tal > 66 ? neighbours::Focus::Gossip : p.war > 66 ? neighbours::Focus::People : p.agg > 66 ? neighbours::Focus::Conflict : p.wor > 66 ? neighbours::Focus::Danger : neighbours::Focus::None;
    const neighbours::Policy rule;
    const State now_ = state(c, minute);
    int n = 0;
    const auto put = [&](Memory m, uint8_t kind) {
        const DeedRow& r = kDeed[kind];
        const auto as = m.source == Saw ? neighbours::Sight : m.source == HeardIt ? neighbours::Sound : m.source == ToldBy || m.source == OnTheSet ? neighbours::Conversation : neighbours::Report;
        const double hours = (minute - m.when) / 60, days = hours / 24;
        const int keeps = (r.vivid ? rule.vividDays : rule.dailyDays) + likes.emphasis(as) + (m.strength > 60 ? 2 : 0);
        const bool second = m.source == WasTold || m.source >= OnTheSet;
        if (second && days > (r.group == G_death ? 60 : rule.vividDays)) return;
        m.depth = uint8_t(hours < (r.vivid ? rule.vividHours : rule.hours) ? InDetail : days < rule.dailyDays ? AsDigest : days < keeps ? AsVivid : Hazy);
        if (m.depth == Hazy && !r.vivid && m.strength < 40) return;
        m.weight = (.25f + .0075f * m.strength) * float(std::exp(-days / (2. + keeps))) * (m.depth == Hazy ? .5f : 1.f) * (.8f + .006f * now_.feel[m.feeling]) * (second ? .7f : 1.f);
        int k = n < most ? n++ : most;
        for (; k > 0 && out[k - 1].weight < m.weight; --k) if (k < most) out[k] = out[k - 1];
        if (k < most) out[k] = m;
    };
    uint32_t last = 0;
    for (uint16_t at = head_[c]; at; at = trace[at - 1u].next) {
        const Delta& d = trace[at - 1u];
        const uint32_t id = number_of(d.deed);
        const Row* r = row_of(id);
        if (id == last || !r || double(d.when) / 8 > minute) continue;
        last = id;
        put({id, as_who(c), double(d.when) / 8, d.source, 0, d.what[0] < Feelings ? d.what[0] : uint8_t(Surprise), d.depth, 0, 0, 0}, r->d.kind);
    }
    Told t[kTold];
    for (int i = 0, m = told_of(c, p, minute, t); i < m; ++i) {
        float f[Feelings];
        const int much = appraise(c, p, *t[i].d, 2, 1, f);
        put({t[i].deed, t[i].from, t[i].when, t[i].source, 0, uint8_t(std::max_element(f, f + Feelings) - f), uint8_t((std::max)(much, 8)), t[i].hops, t[i].twist, 0}, t[i].d->kind);
    }
    return n;
}

void talked(uint32_t c, double minute, const Talk& t) {
    if (!g.on || c >= head_.size()) return;
    if (brawl::private_word) brawl::private_word(c,t); // BRAWL
    Kept* k = kept_of(c, true);
    if (!k->talks) k->first = uint16_t((std::max)(0., minute / 1440));
    const int8_t by[kScales] = {t.trust, t.liking, t.respect, t.fear, t.debt, int8_t(t.respect / 3), 0, int8_t(-t.trust / 2)};
    const double days = k->talks ? (minute - k->last) / 1440 : 0;
    for (int i = 0; i < kScales; ++i) k->v[i] = int8_t(clamp((i == ScDebt ? float(k->v[i]) : faded(k->v[i], days)) + clamp(by[i], -40.f, 40.f), -100.f, 100.f));
    // One talk is many exchanges: what follows within twenty minutes of the clock belongs to it.
    if (!k->talks || minute - k->last > 20 || minute < k->last) k->talks = uint16_t((std::min)(int(k->talks) + 1, 65535));
    k->last = uint32_t((std::max)(0., minute));
    const uint8_t kind = t.kind && t.kind < DeedKinds ? t.kind : uint8_t(Talked);
    if(kind==Kindness || kind==Help) for(auto& crowd:focus::town().groups)
        if(crowd.type && !crowd.tended && crowd.event.subject==c && crowd.phase<focus::Disperse) {
            // A private talk is also a visible kindness if she went over to someone in trouble.
            deed({kLara,as_who(c),Kindness,crowd.event.p.x*kM,crowd.event.p.z*kM,minute,0});
            break;
        }
    const uint32_t n = ++last_deed;
    ring[n % kRing] = {n, {kLara, as_who(c), kind, 0, 0, minute, kDeed[kind].size}};
    Pair best[2] = {};
    uint8_t f[Feelings];
    std::memcpy(f, t.feel, sizeof f);
    for (Pair& b : best) {
        const int i = int(std::max_element(f, f + Feelings) - f);
        if (f[i] < 2) break;
        b = {uint8_t(i), int8_t((std::min)(int(f[i]), 60))};
        f[i] = 0;
    }
    leave(c, n, minute, best[0], best[1], ToldBy, float((std::max)(int(best[0].much), 12)));
    for (int i = 0; i < npromise; ++i)                      // she came back: early or late on the day will do
        if (promise[i].citizen == c && minute > promise[i].due - 600) {
            const Deed d = {kLara, as_who(c), PromiseKept, 0, 0, minute, 0};
            promise[i] = promise[--npromise];
            deed(d);
            break;
        }
}
void promised(uint32_t c, double due, uint8_t what) {
    if (!g.on || c >= head_.size()) return;
    for (int i = 0; i < npromise; ++i) if (promise[i].citizen == c) { promise[i].due = due; promise[i].what = what; return; }
    if (npromise < kPromises) promise[npromise++] = {c, due, what, false};
}
int promises(Promise_* out, int most) {
    const int n = (std::min)(most, npromise);
    for (int i = 0; i < n; ++i) out[i] = promise[i];
    return n;
}

void lara_learns(uint32_t a, uint32_t b, uint8_t rel) {
    if (!g.on || a >= head_.size() || b >= head_.size() || rel >= citizens::RCount || lara_knows(a, b, rel)) return;
    if (nlearned == kLearned) { std::memmove(learned, learned + 1, sizeof(Learned) * (kLearned - 1)); --nlearned; }
    learned[nlearned++] = {uint16_t(a), uint16_t(b), rel, 0};
}
bool lara_tells(uint32_t b, uint32_t a, int matter) {
    if (!g.on || !g.world.told || a >= head_.size() || b >= head_.size()) return false;
    const double minute = g.now.minute;
    float hour = 0;
    const int day = day_of(minute, hour);
    if (!g.world.told->tell(b, a, matter, citizens::day_of_year(day))) return false;
    stale(a);
    stale(b);
    const uint32_t n = ++last_deed;
    ring[n % kRing] = {n, {kLara, as_who(a), Revealed, 0, 0, minute, kDeed[Revealed].size}};
    leave(b, n, minute, {Sorrow, 30}, {Surprise, 40}, ToldBy, 50);
    // He has it out with him the same evening, or the next if it is late: until then the other suspects nothing.
    const double evening = (day + (hour > 20 ? 1 : 0)) * 1440. + (19.2 + 1.8 * share(b, n)) * 60;
    leave(a, n, evening, {Anger, 34}, {Shame, 34}, Saw, 60);
    if (nboil < kBoils) {
        int k = nboil++;
        const uint16_t home = seg_at(digest(b, day), 27.5f).place;
        const auto& at = g.world.net->places;
        for (; k > next_boil && boil[k - 1].at > evening; --k) boil[k] = boil[k - 1];
        boil[k] = {evening, b, a, Quarrel, home < at.n ? at[home].x : 0.f, home < at.n ? at[home].z : 0.f};
    }
    return true;
}
bool lara_knows(uint32_t a, uint32_t b, uint8_t rel) {
    if (!g.on || rel >= citizens::RCount) return false;
    const citizens::RelRow& r = citizens::relation(rel);
    if (r.knows == citizens::KnownAll) return true;
    const auto spoken = [&](uint32_t c) { const Kept* k = kept_of(c, false); return k && k->talks; };
    if (r.knows == citizens::KnownCircle && (spoken(a) || spoken(b))) return true;
    for (int i = 0; i < nlearned; ++i) if ((learned[i].a == a && learned[i].b == b && learned[i].rel == rel) || (learned[i].a == b && learned[i].b == a && learned[i].rel == r.inverse)) return true;
    return false;
}
void consequence(uint32_t c, uint32_t matter, double minute, Outcome o) {
    if (!g.on || c >= written.size()) return;
    written[c] = 1;
    stale(c);
    for (int i = 0; i < nledger; ++i)
        if (book_[i].citizen == c && book_[i].matter == matter) { book_[i].outcome = o; book_[i].minute = minute; return; }
    if (nledger == kLedger) { std::memmove(book_, book_ + 1, sizeof(Ledger) * (kLedger - 1)); --nledger; }
    book_[nledger++] = {c, matter, minute, uint8_t(o)};
}
Outcome outcome(uint32_t c, uint32_t matter) {
    for (int i = 0; i < nledger; ++i) if (book_[i].citizen == c && book_[i].matter == matter) return Outcome(book_[i].outcome);
    return Open_;
}
int ledger(Ledger* out, int most) {
    const int n = (std::min)(most, nledger);
    for (int i = 0; i < n; ++i) out[i] = book_[nledger - 1 - i];
    return n;
}

// ------------------------------------------------------------------------------------------------ words
namespace {
int last_sound(const std::wstring& s) {                     // the closing consonant of a Korean word, 8 is l
    for (size_t i = s.size(); i--;) if (s[i] >= 0xAC00 && s[i] <= 0xD7A3) return (s[i] - 0xAC00) % 28;
    return 0;
}
void swap_all(std::wstring& s, const wchar_t* what, const std::wstring& with) {
    const size_t n = std::wcslen(what);
    for (size_t i = 0; (i = s.find(what, i)) != std::wstring::npos; i += with.size()) s.replace(i, n, with);
}
}
void in::particles(std::wstring& s) {
    static const struct { const wchar_t *mark, *shut, *open; } pair[] = {
        {L"[\uc774]", L"\uc774", L"\uac00"}, {L"[\uc744]", L"\uc744", L"\ub97c"}, {L"[\uc740]", L"\uc740", L"\ub294"}, {L"[\uacfc]", L"\uacfc", L"\uc640"}, {L"[\uc73c\ub85c]", L"\uc73c\ub85c", L"\ub85c"}};
    for (const auto& p : pair)
        for (size_t i; (i = s.find(p.mark)) != std::wstring::npos;) {
            const int f = last_sound(s.substr(0, i));
            s.replace(i, std::wcslen(p.mark), !f || (f == 8 && p.open[0] == 0xb85c) ? p.open : p.shut);
        }
    if (s.find(L"\ub204\uad70\uac00\uac00") != std::wstring::npos) swap_all(s, L"\ub204\uad70\uac00\uac00", L"\ub204\uad70\uac00");
}
namespace {
std::wstring name_of(uint32_t who, bool ko, bool by_name = false) {
    if (who == kLara && by_name) return ko ? L"\ub77c\ub77c" : L"Lara";
    if (who == kLara) return ko ? L"\uba38\ub9ac \ub54b\uc740 \uc5ec\uc790" : L"the woman with the plait";
    if (who == kNobody || !g.on || as_citizen(who) >= uint32_t(g.world.book->citizens())) return ko ? L"\ub204\uad70\uac00" : L"somebody";
    return g.world.book->name(as_citizen(who), ko);
}
}
// "BUNCE, Helen. Suddenly, on Saturday the 19th of April, aged 54. The Minster, Thursday, half past ten."
std::wstring notice(uint32_t c, bool ko) {
    static const wchar_t* const day_en[] = {L"Monday", L"Tuesday", L"Wednesday", L"Thursday", L"Friday", L"Saturday", L"Sunday"};
    static const wchar_t* const day_ko[] = {L"\uc6d4\uc694\uc77c", L"\ud654\uc694\uc77c", L"\uc218\uc694\uc77c", L"\ubaa9\uc694\uc77c", L"\uae08\uc694\uc77c", L"\ud1a0\uc694\uc77c", L"\uc77c\uc694\uc77c"};
    static const wchar_t* const month[] = {L"January", L"February", L"March", L"April", L"May", L"June", L"July", L"August", L"September", L"October", L"November", L"December"};
    const Lost* l = g.on ? lost_of(c) : nullptr;
    if (!l) return {};
    float h = 0;
    const int day = day_of(double(l->when) / 8, h);
    const almanac::Date on = almanac::date(citizens::day_of_year(day)), at = almanac::date(citizens::day_of_year(day + 5));
    const std::wstring name = g.world.book->name(c, ko), age = std::to_wstring(g.world.book->age(c)), church = l->church == kNone_ ? std::wstring() : g.world.book->place(l->church, ko, true);
    if (ko)
        return name + L" \uc528\uac00 " + std::to_wstring(on.month) + L"\uc6d4 " + std::to_wstring(on.day) + L"\uc77c " + day_ko[on.weekday] + L" \uac11\uc790\uae30 \uc138\uc0c1\uc744 \ub5a0\ub0ac\uc2b5\ub2c8\ub2e4. \ud5a5\ub144 " + age + L"\uc138. \uc7a5\ub840\ub294 " +
               day_ko[at.weekday] + L" \uc624\uc804 \uc5f4 \uc2dc \ubc18, " + church + L".";
    const size_t cut = name.rfind(L' ');
    std::wstring last = cut == std::wstring::npos ? name : name.substr(cut + 1);
    for (wchar_t& q : last) q = wchar_t(towupper(q));
    const wchar_t* th = on.day % 10 == 1 && on.day != 11 ? L"st" : on.day % 10 == 2 && on.day != 12 ? L"nd" : on.day % 10 == 3 && on.day != 13 ? L"rd" : L"th";
    std::wstring place = church;
    if (!place.empty()) place[0] = wchar_t(towupper(place[0]));
    return last + (cut == std::wstring::npos ? L"." : L", " + name.substr(0, cut) + L".") + L" Suddenly, on " + day_en[on.weekday] + L" the " + std::to_wstring(on.day) + th + L" of " + month[on.month - 1] + L", aged " + age +
           L". " + place + L", " + day_en[at.weekday] + L", half past ten.";
}
namespace {
// "outside The Three Herons": the nearest place with a name, or nothing.
std::wstring at_words(uint32_t n, const Deed& d, bool ko) {
    static struct { uint32_t n = 0; int place = -1; } kept_at[32];
    auto& k = kept_at[n % 32];
    if (k.n != n) {
        k = {n, -1};
        const auto& at = g.world.net->places;
        float least = 45 * kM;
        if (d.x || d.z) for (uint32_t i = 0; i < at.n; ++i) {
            const uint8_t w = at[i].kind;
            if (w != traffic::Shop && w != traffic::Pub && w != traffic::Cafe && w != traffic::Church && w != traffic::Station && w != traffic::Hall && w != traffic::School) continue;
            const float l = std::hypot(at[i].x - d.x, at[i].z - d.z);
            if (l >= least) continue;
            const std::wstring name = g.world.book->place(int(i), false, true);              // "a cafe table" is no name
            if (!name.empty() && !(name[0] >= L'a' && name[0] <= L'z')) { least = l; k.place = int(i); }
        }
    }
    const std::wstring w = g.world.book->place(k.place, ko, true);
    return w.empty() ? w : ko ? w + L" \uc55e\uc5d0\uc11c " : L" outside " + w;
}
std::wstring filled(std::wstring s, uint32_t n, const Deed& d, bool ko, bool by_name) {
    if (const size_t a = s.find(L"{at"); a != std::wstring::npos) {
        const size_t e = s.find(L'}', a);
        std::wstring w = at_words(n, d, ko);
        if (w.empty() && s[a + 3] == L':') w = s.substr(a + 4, e - a - 4);
        s.replace(a, e + 1 - a, w);
    }
    if (ko && d.to == kNobody) swap_all(s, L"{to} \ucc28", L"\ub0a8\uc758 \ucc28");                     // "somebody's car"
    swap_all(s, L"{who}", name_of(d.who, ko, by_name));
    swap_all(s, L"{to}", name_of(d.to, ko, by_name));
    if (ko) particles(s);
    return s;
}
}
std::wstring deed_words(uint32_t n, uint8_t twist, bool ko, bool by_name) {
    Deed d;
    if (!deed_of(n, d)) return {};
    if (lasttrain::ours(n)) return lasttrain::word(lasttrain::line(n,twist), ko);
    const DeedRow& r = kDeed[d.kind];
    // The wrong end of it is that the other one was to blame. Nobody says that of a child.
    if (twist == 2 && d.to != kNobody && d.to != kLara && person(as_citizen(d.to)).age < 14) twist = 0;
    const Said& q = r.line[twist < 4 && r.line[twist].en ? twist : 0];
    return filled(ko ? q.ko : q.en, n, d, ko, by_name);
}
bool harmful(uint8_t kind) { return kind < DeedKinds && hard(kDeed[kind].group); }
namespace {
// Each keeps the level he always speaks at, as in city_small.cpp.
const wchar_t* voice(uint32_t c, const Spoken& q, bool ko) { return !ko ? q.en : g.world.book->manner(c) == 1 && q.formal ? q.formal : q.ko; }
}
std::wstring to_her(uint32_t c, double minute, bool ko, uint32_t* which) {
    Memory m[12];
    if (!g.on || c >= head_.size()) return {};
    const Person p = person(c);
    for (int i = 0, n = memories(c, minute, m, 12); i < n; ++i) {
        Deed d;
        if (!deed_of(m[i].deed, d) || d.who != kLara || d.to != as_who(c) || (m[i].depth == Hazy && !kDeed[d.kind].vivid)) continue;
        const DeedRow& r = kDeed[d.kind];
        int k = 0;
        while (k < 6 && r.face[k].en) ++k;
        const Spoken* q = k ? &r.face[dice(c, m[i].deed) % uint32_t(k)] : nullptr;
        if (p.age < 13) q = r.face[6].en ? &r.face[6] : hard(r.group) ? nullptr : q;
        // Whoever has manners swallows it now and then, and is only a little short with her.
        if (!q || (p.age > 12 && hard(r.group) && d.kind != KnockedDown && d.kind != Theft && p.courtesy > 78 && share(c, m[i].deed ^ 0x99) < .35f)) continue;
        if (which) *which = m[i].deed;
        return filled(voice(c, *q, ko), m[i].deed, d, ko, false);
    }
    for (int i=0,n=memories(c,minute,m,12);i<n;++i) {
        Deed d;
        if (m[i].source==HeardIt || !deed_of(m[i].deed,d) || d.who!=kLara || minute-d.minute>4320 || minute-d.minute<2) continue;
        const char* key=d.kind==InHarbour?"into_the_water":d.kind==OnTheCar?"stands_on_it":d.kind==Weapon?"gun_out":nullptr;
        if (!key) continue;
        if (which) *which=m[i].deed;
        auto e=world::event(key);
        if (e) return ko ? std::wstring(L"\uc5b4, ")+e->ko+L" \ub9de\uc73c\uc2dc\uc8e0?" : std::wstring(L"You're ")+e->en+L", aren't you?";
    }
    return {};
}
std::wstring met_her(uint32_t c, double minute, bool ko) {
    uint32_t n = 0;
    Deed d = {};
    if (to_her(c, minute, ko, &n).empty() || !deed_of(n, d)) return {};
    const uint32_t r = dice(c, n ^ 0x3A);
    const Spoken& q = hard(kDeed[d.kind].group) ? kAgainBad[r % (sizeof kAgainBad / sizeof *kAgainBad)] : kAgainGood[r % (sizeof kAgainGood / sizeof *kAgainGood)];
    return voice(c, q, ko);
}
namespace in {
// The reason of his mood: what was done to him is only named, not told as of somebody else.
std::wstring named(uint32_t n, uint32_t c, bool ko) {
    Deed d;
    if (deed_of(n, d) && d.to == as_who(c) && kDeed[d.kind].face[7].en) return filled(ko ? kDeed[d.kind].face[7].ko : kDeed[d.kind].face[7].en, n, d, ko, false);
    return deed_words(n, 0, ko);
}
}

// ------------------------------------------------------------------------------------------------ kept with the year
namespace {
constexpr uint32_t kMagic = 0x31534D4B, kVersion = 4, kTail = 0x4C494154;       // "KMS1", "TAIL"
struct SaveHead { uint32_t magic, version, people, last_deed, next_trace, traces, deeds, rooms, kept, promises, ledger, lost, learned, told, check; };
uint32_t sum_of(const uint8_t* p, size_t n) { return neighbours::hash(p, n); }
}
void save(std::vector<uint8_t>& out) {
    out.clear();
    if (!g.on) return;
    SaveHead h = {kMagic, kVersion, uint32_t(head_.size()), last_deed, next_trace, 0, 0, 0, uint32_t(nkept), uint32_t(npromise), uint32_t(nledger), uint32_t(nlost), uint32_t(nlearned), 0, 0};
    out.resize(sizeof h);
    const auto add = [&](const void* p, size_t n) { const uint8_t* b = static_cast<const uint8_t*>(p); out.insert(out.end(), b, b + n); };
    // Traces in the order they were made, so that the chains can be tied again.
    for (uint32_t i = next_trace > kDeltas ? next_trace - kDeltas : 0; i < next_trace; ++i) if (trace[i % kDeltas].depth) { add(&trace[i % kDeltas], sizeof(Delta)); ++h.traces; }
    for (const Row& r : ring) if (r.number) { add(&r, sizeof r); ++h.deeds; }
    for (const Room& r : room) if (r.many && row_of(r.deed)) { add(&r, 8); add(r.word, sizeof(Word) * r.many); ++h.rooms; }
    add(kept.data(), sizeof(Kept) * size_t(nkept));
    add(promise, sizeof(Promise_) * size_t(npromise));
    add(book_, sizeof(Ledger) * size_t(nledger));
    add(lost_, sizeof(Lost) * size_t(nlost));
    add(pinned, sizeof(Row) * size_t(nlost));
    add(learned, sizeof(Learned) * size_t(nlearned));
    if (g.world.told) { const std::vector<uint8_t> t = g.world.told->save(); h.told = uint32_t(t.size()); add(t.data(), t.size()); }
    const uint32_t tail[2] = {kTail, uint32_t(nlaid)};
    add(tail, sizeof tail);
    add(laid_, sizeof(LaidUp) * size_t(nlaid));
    add(&settled_at, sizeof settled_at);
    add(&settled_to, sizeof settled_to);
    add(&will::gifts(),sizeof(will::Gifts));
    if (lasttrain::book.start >= 0) {
        add(&lasttrain::book,sizeof lasttrain::book);
        add(lasttrain::known.data(),lasttrain::known.size()*sizeof(lasttrain::WordOfMouth));
    }
    h.check = sum_of(out.data() + sizeof h, out.size() - sizeof h);
    std::memcpy(out.data(), &h, sizeof h);
}
bool load(const uint8_t* data, size_t size) {
    if (!g.on) return false;
    SaveHead h;
    if (size < sizeof h) return false;
    std::memcpy(&h, data, sizeof h);
    if (h.magic != kMagic || (h.version != 3 && h.version != kVersion) || h.check != sum_of(data + sizeof h, size - sizeof h) || h.traces > kDeltas || h.deeds > kRing || h.rooms > kNewsRooms || h.kept > kBonds ||
        h.promises > kPromises || h.ledger > kLedger || h.lost > kLost || h.learned > kLearned) return false;
    news_open();
    if (h.people != head_.size()) return false;             // of a town with other people in it: nobody remembers
    const uint8_t* p = data + sizeof h;
    const uint8_t* const e = data + size;
    const auto take = [&](void* to, size_t n) { if (size_t(e - p) < n) return false; std::memcpy(to, p, n); p += n; return true; };
    bool ok = true;
    last_deed = h.last_deed;
    for (uint32_t i = 0; ok && i < h.traces; ++i) {
        Delta d;
        ok = take(&d, sizeof d) && d.who < head_.size() && d.what[0] < Feelings + Needs && d.what[1] < Feelings + Needs;
        if (!ok) break;
        d.next = head_[d.who];
        trace[i] = d;
        head_[d.who] = uint16_t(i + 1);
    }
    next_trace = h.traces;
    for (uint32_t i = 0; ok && i < h.deeds; ++i) { Row r; ok = take(&r, sizeof r) && r.d.kind < DeedKinds && r.number; if (ok) ring[r.number % kRing] = r; }
    if (ok) {                                               // what was on the news and in the paper follows from the deeds, in their order
        std::vector<Row> all;
        for (const Row& r : ring) if (r.number) all.push_back(r);
        std::sort(all.begin(), all.end(), [](const Row& a, const Row& b) { return a.number < b.number; });
        for (const Row& r : all) air(r.number, r.d);
    }
    for (uint32_t i = 0; ok && i < h.rooms; ++i) {
        ok = take(&room[i], 8) && room[i].many <= kWords && take(room[i].word, sizeof(Word) * room[i].many);
        for (int k = 0; ok && k < room[i].many; ++k) { ok = room[i].word[k].who < told.size() && room[i].word[k].from < told.size() && room[i].word[k].twist < 4; if (ok) told[room[i].word[k].who] |= 1u << i; }
    }
    ok = ok && take(kept.data(), sizeof(Kept) * h.kept);
    for (uint32_t i = 0; ok && i < h.kept; ++i) { ok = kept[i].who < bond_at.size(); if (ok) bond_at[kept[i].who] = uint16_t(i + 1); }
    nkept = int(h.kept);
    ok = ok && take(promise, sizeof(Promise_) * h.promises) && take(book_, sizeof(Ledger) * h.ledger) && take(lost_, sizeof(Lost) * h.lost) && take(pinned, sizeof(Row) * h.lost) && take(learned, sizeof(Learned) * h.learned);
    nlearned = ok ? int(h.learned) : 0;
    if (g.world.told) g.world.told->forget();
    if (ok && h.told) { std::vector<uint8_t> t(h.told < 1u << 16 ? h.told : 0); ok = !t.empty() && take(t.data(), t.size()); if (ok && g.world.told) g.world.told->load_told(t.data(), t.size()); }
    npinned = ok ? int(h.lost) : 0;
    npromise = int(h.promises);
    nledger = int(h.ledger);
    nlost = ok ? int(h.lost) : 0;
    for (int i = 0; ok && i < nlost; ++i) { ok = lost_[i].who < struck_.size(); if (ok) { count_in(lost_[i]); fold_again(lost_[i]); } }
    uint32_t tail[2] = {};
    if (ok && size_t(e - p) > sizeof tail) {                // since 23 December
        ok = take(tail, sizeof tail) && tail[0] == kTail && tail[1] <= kLaid && take(laid_, sizeof(LaidUp) * tail[1]) && take(&settled_at, sizeof settled_at) && take(&settled_to, sizeof settled_to);
        for (uint32_t i = 0; ok && i < tail[1]; ++i) { ok = laid_[i].who < struck_.size(); if (ok) { struck_[laid_[i].who] |= 4; stale(laid_[i].who); } }
        nlaid = ok ? int(tail[1]) : 0;
        ok = ok && std::isfinite(settled_at) && settled_to >= 0 && settled_to <= 1;
    }
    for (int i = 0; ok && i < npromise; ++i) ok = promise[i].citizen < head_.size();
    for (int i = 0; ok && i < nledger; ++i) { ok = book_[i].citizen < written.size() && book_[i].outcome <= Harmed; if (ok) { written[book_[i].citizen] = 1; stale(book_[i].citizen); } }
    if(ok && h.version>=4) {
        auto& v=will::gifts();
        ok=take(&v,sizeof v) && v.count<=32 && (!v.loan || (v.lender<h.people && (v.loan==5 || v.loan==6)));
        for(unsigned j=0;ok && j<v.count;++j) {
            auto& q=v.entries[j];
            ok=q.citizen<h.people && q.item<=11 && std::isfinite(q.minute);
        }
    }
    if (ok && p != e) ok = lasttrain::read(p,size_t(e-p));
    if (!ok) news_open();
    focus::town()={};
    if(ok) for(const Row& r:ring) if(r.number && (r.d.kind==Killed || r.d.kind==KnockedDown))
        focus::town().bad_day=(std::max)(focus::town().bad_day,int(r.d.minute/1440));
    return ok;
}
void forget() {
    if (!g.on) return;
    if (g.world.told) g.world.told->forget();
    for (int i = 0; i < nledger; ++i) stale(book_[i].citizen);
    for (int i = 0; i < nlost; ++i) fold_again(lost_[i]);
    nledger = 0;
    news_open();
    act_open();
}
const char* street_claim(uint32_t citizen,uint32_t number) {
    static const char* const answer[]={"","hot","slipped","fine","looking","sorry"};
    if(g.on && citizen<told.size()) for(int k=0;k<kNewsRooms;++k) {
        if(room[k].deed!=number || !(told[citizen]&(1u<<k))) continue;
        if(auto w=word_in(k,citizen);w && w->when<=clock_of(g.now.minute) && (w->pad&255)<6)
            return answer[w->pad&255];
    }
    return "";
}
} }
namespace trmod { namespace focus {
const char* claim(uint32_t citizen,uint32_t number) {return minds::street_claim(citizen,number);}
} }
