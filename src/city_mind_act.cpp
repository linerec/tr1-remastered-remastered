// Whom one looks at in Kingsmere, and what they do of their own accord. See city_mind.h.
//
// Five tiers. The town: nothing. Whoever is on foot: a look at his state every four seconds, and a decision only where he
// asks for one. The nearest forty: four times a second, with what is round them. The six she might speak to: chosen by
// score, and kept a while. The one she speaks to. All of it staggered, so that no step has more to do than another.
//
// What somebody does is a card (minds_cards.txt), drawn from the short list of his situation: habits, not thoughts.
#include "city_mind_in.h"
#include "city_focus.h"
#include "city_will.h"
#include "city_feel.h" // FEEL
#include "city_world.h"

#include <cstring>
#ifdef FOCUSROOM_TIME
#include <chrono>
extern void focus_elapsed(double);
#endif

#include "city_people.h"
#include "year_air.h"

namespace trmod { namespace minds {
namespace in {
struct Cond { uint8_t of, what, op; int32_t v; };           // op: 0 less, 1 more, 2 any of these bits, 3 none of them
struct Do { uint8_t verb, act, manner, look, to; };
struct Beat { uint8_t lo, hi; Do role[3]; };
struct Gauged { uint8_t gauge, op, back; int8_t v; };
constexpr int kRelWords = (int(citizens::RCount) + 63) / 64;
// how: 0 nobody, 1 company, 2 a tie, 3 a foe, 4 a stranger, 5 anybody, 6 a relation. rel, also: any of these of the first to him; two: of the second to the third
struct Other { uint8_t how; uint32_t ties; uint8_t near_; int8_t close; uint64_t rel[kRelWords], also[kRelWords], two[kRelWords]; uint8_t nums; Gauged num[3]; };
struct Card { const char* name; float w; uint16_t rest, apart, again, cond; uint8_t conds; uint16_t beat; uint8_t beats, roles; Other with[2]; };
#include "minds_cards.inl"
constexpr int kCards = int(sizeof kCard / sizeof *kCard);
enum Verb : uint8_t { On, Stop, Go, In, To, Back, Run };

uint32_t lies_there = ~0u;
namespace {
constexpr float kM = 434;
constexpr int kPlays = 320, kNear = 40, kLately = 128, kMost = 6;
struct Slot {
    uint32_t who = ~0u;
    State s = {};
    Bond b = {};
    double looked = -1e9, rest = 0, waits = 0;              // seconds: when he was looked at, until when he does nothing of the kind, since when he stands
    double chosen = -1;                                     // since when he is one of the six
    float gaze = 0, score = 0;
    int16_t play = -1;
    uint16_t lately[4] = {};
    uint32_t is = 0;                                        // the bits of minds_cards.py IS that do not change from step to step
    uint8_t tier = 1, manner = 0, doing = 0, at = 0;
    bool of_her = false;                                    // has heard of her
    // an answer he owes to something that has just happened
    uint32_t deed = 0;
    uint8_t group = 0, part = 0, step = 0;
    float times = 0;                                        // how often lately somebody was hard on him, or before his eyes
    double since = -1e9;
    // those who are something to him and whom he has seen already: a meeting is one only once
    uint32_t met[8] = {~0u, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u};
    uint8_t nmet = 0, close_ = 0;                            // close_: a bit for each of them who has come within six metres
    // something terrible near by (city_mind_alarm.inl): the deed, what falls to him, how far he is with it, how far off he wants to be
    uint32_t al = 0;
    uint8_t lot = 0, phase = 0, haste = 0;
    bool saw = false, own = false, stays = false;
    int16_t place = -1;
    float keep = 0;
    double due = 0;
    double shaken = 0;                                      // indoors: seconds when somebody fired in that room; 0 never
};
struct Play {
    uint16_t card = 0;
    int8_t beat = 0;
    uint8_t roles = 0;
    int16_t slot[3] = {-1, -1, -1};
    uint32_t who[3] = {};
    double until = 0;
    int32_t it = -1, place = -1;                            // what it is about, where he goes
    bool on = false;
};
struct Lately { uint16_t card = 0; float x = 0, z = 0; double when = -1e9; };

std::vector<Slot> slot;
std::vector<float> px, pz;                                  // a copy side by side: who is near is asked often
std::vector<int16_t> follower;                              // who goes with him, -1 nobody
std::vector<uint8_t> call_;                                 // 1: ask me now
std::vector<uint8_t> kids;                                  // while something is cast: he has a child with him, or is one
Play play[kPlays];
Lately lately[kLately];
uint32_t nlately = 0, tick = 0, drawn = 0;
int near_[kNear], nnear = 0;
int six[kMost], nsix = 0;
// Shops, seats and shelter by cell.
constexpr int kCell = 8, kSide = 128; // JOY grid
std::vector<uint16_t> cell_first, cell_list;
Errand want;
double want_next = 240, want_until = 0, want_police = 0;
int want_state = 0;                                         // 1 on his way to her, 2 before her
struct { uint32_t who = kNobody; double from = 0; Perform p; } acts_;                  // the one she speaks to, and what he does with it

// Whoever is in the room she is in comes after the walkers, from outside_ on.
int outside_ = 0, inside_ = 0;
const walkers::Indoor* inmates_ = nullptr;
std::vector<int16_t> room_slot;                             // by citizen: his slot in there, -1
bool inside(int i) { return i >= outside_; }
const walkers::Indoor& indoor(int i) { return inmates_[i - outside_]; }
bool gone(const walkers::Walker& w) { return w.doing == walkers::Away && !w.hid; }     // not only in a shop for a minute
bool there(int i) { return i >= 0 && size_t(i) < slot.size() && slot[size_t(i)].who != ~0u; }
float metres(float x, float z, float a, float b) { return std::hypot(x - a, z - b) / kM; }
float to_her(int i) { return metres(px[size_t(i)], pz[size_t(i)], g.now.x, g.now.z) + (zone(i) != g.now.room ? 60.f : 0.f); }      // behind a wall is far away

template <class F> int find_place(float x, float z, float reach, F good) {               // the nearest one that will do
    if (cell_first.empty()) return -1;
    const auto& at = g.world.net->places;
    const float b = traffic::kBlock * kCell;
    const int r = int(reach * kM / b) + 1, cx = int(x / b), cz = int(z / b);
    int best = -1;
    float least = reach;
    for (int i = (std::max)(cx - r, 0); i <= (std::min)(cx + r, kSide - 1); ++i)
        for (int j = (std::max)(cz - r, 0); j <= (std::min)(cz + r, kSide - 1); ++j)
            for (int k = cell_first[size_t(i * kSide + j)]; k < cell_first[size_t(i * kSide + j + 1)]; ++k) {
                const int p = cell_list[size_t(k)];
                const float d = metres(at[size_t(p)].x, at[size_t(p)].z, x, z);
                if (d < least && good(p)) { least = d; best = p; }
            }
    return best;
}
bool same_side(float x, float z, float a, float b) {        // no carriageway between the two
    const float d = std::hypot(a - x, b - z);
    const int n = int(d / (1.2f * kM));
    for (int i = 1; i < n; ++i) { const int l = g.world.net->lies(x + (a - x) * float(i) / float(n), z + (b - z) * float(i) / float(n)); if (l >= 0 && l & 8) return false; }
    return true;
}
int spot(int i, uint8_t what) {                             // where a card sends him
    using namespace trmod::traffic;
    if (inside(i)) return -1;
    const auto& at = g.world.net->places;
    const auto& w = body(i);
    const float reach = what == Spot_awning ? 24.f : what == Spot_bench ? 46.f : what == Spot_loo ? 90.f : what == Spot_stall ? 30.f : what == Spot_cafe || what == Spot_phone || what == Spot_quay ? 62.f : 42.f;
    return find_place(w.now.x, w.now.z, reach, [&](int p) {
        const uint8_t k = at[size_t(p)].kind;
        const int t = trade(p);
        bool ok = false;
        switch (what) {
        case Spot_awning: ok = k <= Hall && k != Home; break;
        case Spot_bench: ok = k == Bench; break;
        case Spot_shop: ok = k == Shop; break;
        case Spot_cafe: ok = k == Cafe || t == 5; break;
        case Spot_pub: ok = k == Pub; break;
        case Spot_loo: ok = k == Pub || k == Cafe || k == Station || k == Hall; break;
        case Spot_phone: ok = k == Phone; break;
        case Spot_stall: ok = k == Stall; break;
        case Spot_quay: ok = k == Quay; break;
        case Spot_over: ok = k <= Hall && !same_side(w.now.x, w.now.z, at[size_t(p)].x, at[size_t(p)].z); break;
        case Spot_bakery: ok = t >= 2 && t <= 7 && t != 5 && t != 6; break;
        default: break;
        }
        if (!ok || p == w.place) return false;
        if (what == Spot_bench || what == Spot_phone || what == Spot_quay)            // somebody is there
            for (int q = 0; q < int(px.size()); ++q) if (q != i && slot[size_t(q)].who != ~0u && metres(px[size_t(q)], pz[size_t(q)], at[size_t(p)].x, at[size_t(p)].z) < 1.1f) return false;
        return true;
    });
}
int shop_by(int i, float reach) {                           // the shop, stall or place he passes
    if (inside(i)) return -1;                               // he is in it
    const auto& at = g.world.net->places;
    return find_place(px[size_t(i)], pz[size_t(i)], reach, [&](int p) { return trade(p) > 0 && kByTrade[trade(p)] >= 0 && at[size_t(p)].kind <= traffic::Cafe; });
}

uint8_t manner_of(const Slot& a, const Person& p, const walkers::Walker& w) {
    using namespace city;
    const State& s = a.s;
    if (s.seems == Tipsy) return MannerDrunk;
    if (p.age > 74) return MannerOld;
    if ((p.flags & BadBack || p.limits & citizens::Knees) && s.need[Comfort] > 52 && p.age > 34) return MannerLimping;
    if (s.need[Toilet] > 82 || (a.is & Is_late)) return MannerBrisk;
    if (s.sign >= kSign) switch (s.seems) {                 // nearly always there is nothing to see, and he walks as people walk
    case Tired: return MannerTired;
    case Low: return MannerLow;
    case Cross: return MannerCross;
    case Cheerful: case Proud: case Tender: return s.shown[Joy] >= kPlain ? MannerMerry : MannerPlain;
    case Tense: return s.shown[Fear] > kSign ? MannerNervous : MannerBrisk;
    case Afraid: return MannerNervous;
    default: break;
    }
    if (g.now.room < 0 && (g.now.rain > .2f || g.now.wind > .6f)) return MannerBrisk;
    const bool leisure = w.purpose == walkers::ToSee || w.purpose == walkers::ToRest || w.purpose == walkers::ToMarket;
    if (leisure) return MannerStrolling;
    return w.purpose == walkers::ToWork && share(a.who, 0xB1) < .5f ? MannerBrisk : MannerPlain;
}

// ---- one look at somebody
void look(int i) {
    Slot& a = slot[size_t(i)];
    const auto& w = body(i);
    if (gone(w)) { if (a.who != ~0u) a = Slot(); return; }
    if (a.who != w.id) { a = Slot(); a.who = w.id; a.rest = g.now.seconds + 3 + 30 * share(w.id, 0xB2); a.waits = g.now.seconds; }
    const Person p = person(w.id);
    a.s = state(w.id, g.now.minute);
    a.looked = g.now.seconds;
    uint32_t is = p.flags & Woman ? Is_woman : Is_man;
    is |= p.age < 13 ? Is_child : p.age < 18 ? Is_teen : Is_adult;
    if (p.age > 64) is |= Is_old;
    const auto put = [&](bool yes, uint32_t bit) { if (yes) is |= bit; };
    put(p.flags & HasDog, Is_dog); put(p.flags & Smoker, Is_smoker); put(p.flags & Drinker, Is_drinker); put(p.flags & Rovers, Is_rovers); put(p.flags & HasKids, Is_kids);
    put(p.flags & (HasSmall | HasBaby), Is_small); put(p.standing == Visits, Is_stranger); put(p.flags & Foreign, Is_foreign); put(p.flags & Reads, Is_books); put(p.flags & Plays, Is_music);
    // Late: his diary has him there by now.
    if ((w.purpose == walkers::ToWork || w.purpose == walkers::ToSchool) && (w.doing == walkers::Walk || w.doing == walkers::Hurry)) {
        float hour = 0;
        const Digest& d = digest(w.id, day_of(g.now.minute, hour));
        const Seg& q = seg_at(d, hour);
        put(q.at == AtWork || q.at == InSchool, Is_late);
    }
    if (a.tier > 1) {
        a.b = bond(w.id);
        News v[6];
        a.of_her = false;
        for (int k = 0, n = heard(w.id, g.now.minute, v, 6); k < n; ++k) { Deed d; a.of_her = a.of_her || (deed_of(v[k].deed, d) && d.who == kLara); }
        put(a.b.talks > 0, Is_knows); put(a.of_her, Is_heardof); put(a.b.liking > 10 && a.b.trust > -5 && (a.b.talks || a.b.debt > 0), Is_likes); put(a.b.fear > 22, Is_fears); put(a.b.liking < -12 && a.b.fear < 23, Is_dislikes);
        put(a.b.admiration > 42 && a.b.wariness < 60, Is_fan); put(a.b.envy > 38 && a.b.envy > a.b.admiration - 14, Is_envious); put(a.b.wariness > 52, Is_wary); put(p.flags & Police, Is_police);
        // Moods are catching: a laughing group warms.
        float joy = 0;
        int n = 0;
        for (int k = 0; k < nnear; ++k) {
            const int o = near_[k];
            if (o == i || !there(o) || zone(o) != zone(i) || metres(px[size_t(o)], pz[size_t(o)], px[size_t(i)], pz[size_t(i)]) > 5) continue;
            joy += slot[size_t(o)].s.feel[Joy]; ++n;
        }
        if (n) {
            a.s.feel[Joy] = uint8_t(clamp(a.s.feel[Joy] + .16f * (joy / n - a.s.feel[Joy]), 0, 100));
        }
    }
    a.is = is;
    a.manner = manner_of(a, p, w);
}

// ---- a card's conditions
// Who is round him, looked for once however many cards ask: up to fourteen metres, with what they are to him.
struct Hood { struct One { int i; float d; const Tie* t; uint64_t rel[kRelWords]; } one[40]; int n = -1; };
bool any_of(const uint64_t* a, const uint64_t* b) { for (int i = 0; i < kRelWords; ++i) if (a[i] & b[i]) return true; return false; }
bool any(const uint64_t* a) { return any_of(a, a); }
int today() { float h = 0; return citizens::day_of_year(day_of(g.now.minute, h)); }
// All that a is to b, a bit for each relation that holds on this day.
void what_to(uint32_t a, uint32_t b, uint64_t* out) {
    for (int i = 0; i < kRelWords; ++i) out[i] = 0;
    int n = 0;
    const uint64_t* f = g.world.book->between(a, b, n);
    for (int i = 0; i < n; ++i) {
        const citizens::Fact q = citizens::fact(f[i]);
        if (!i && g.world.book->has(a, b, citizens::RFriendOf, today())) out[citizens::RFriendOf >> 6] |= 1ull << (citizens::RFriendOf & 63);
        if (g.world.book->holds(f[i], today()) && !g.world.book->struck(a, f[i])) out[q.rel >> 6] |= 1ull << (q.rel & 63);
    }
    uint64_t more[16];                                      // what Lara has brought about between them
    for (int i = 0, m = g.world.book->later(a, more, 16); i < m; ++i) { const citizens::Fact q = citizens::fact(more[i]); if (q.to == b) out[q.rel >> 6] |= 1ull << (q.rel & 63); }
}
bool gauged(const Other& o, uint32_t a, uint32_t b) {
    citizens::Stance s[2];
    bool have[2] = {};
    for (int i = 0; i < o.nums; ++i) {
        const Gauged& q = o.num[i];
        if (!have[q.back]) { s[q.back] = q.back ? g.world.book->stance(b, a, today()) : g.world.book->stance(a, b, today()); have[q.back] = true; }
        if (!(q.op ? s[q.back].g[q.gauge] > q.v : s[q.back].g[q.gauge] < q.v)) return false;
    }
    return true;
}
struct Eye { int i = -1; int by = -2; Hood* hood = nullptr; };
// Those who are something to him first: there are a dozen of them, and where each is, is known at once.
void look_round(int me, Hood& h, bool strangers = true) {
    h.n = 0;
    const float x = px[size_t(me)], z = pz[size_t(me)], reach = 14 * kM;
    const uint32_t who = slot[size_t(me)].who;
    const Tie* t = nullptr;
    const int m = ties(who, &t), many = int(px.size()), mine = zone(me), from = mine >= 0 ? outside_ : 0;
    const auto away = [&](int k) { const float dx = px[size_t(k)] - x, dz = pz[size_t(k)] - z; return std::fabs(dx) > reach || std::fabs(dz) > reach ? 1e9f : std::sqrt(dx * dx + dz * dz); };
    for (int i = 0; i < m && h.n < 30; ++i) {
        const int k = slot_of(t[i].who);
        if (!there(k) || k == me || zone(k) != mine) continue;             // a wall between them
        const float d = away(k);
        if (d > reach) continue;
        Hood::One& u = h.one[h.n++];
        u = {k, d / kM, t + i, {}};
        what_to(who, t[i].who, u.rel);
    }
    const int known = h.n;
    for (int k = from; strangers && k < many && h.n < 40; ++k) {
        const float d = away(k);
        if (d > reach || k == me || slot[size_t(k)].who == ~0u || zone(k) != mine) continue;
        bool there_ = false;
        for (int i = 0; i < known; ++i) there_ = there_ || h.one[i].i == k;
        if (!there_) h.one[h.n++] = {k, d / kM, nullptr, {}};
    }
}
int32_t value(Eye& e, uint8_t what) {
    const Slot& a = slot[size_t(e.i)];
    const auto& w = body(e.i);
    if (what <= F_safety) return a.s.need[what];
    if (what <= F_surprise) return a.s.shown[what - F_joy];
    if (what >= F_in_joy && what <= F_in_surprise) return a.s.feel[what - F_in_joy];
    if (what >= F_agg && what <= F_wor) { const Person p = person(a.who); return (&p.agg)[what - F_agg]; }
    switch (what) {
    case F_stress: return a.s.stress;
    case F_energy: return a.s.energy;
    case F_age: return person(a.who).age;
    case F_hour: { float h = 0; day_of(g.now.minute, h); return int32_t(h); }
    case F_warm: { static double at = -1e9; static int32_t warm = 12;                    // once a minute
        if (std::fabs(g.now.minute - at) > 1) { const double d = std::floor(g.now.minute / 1440); at = g.now.minute; warm = int32_t(year::air(citizens::day_of_year(int(d)), float((at - d * 1440) / 60)).warm); }
        return warm; }
    case F_rain: return int32_t(g.now.rain * 100);
    case F_snow: return int32_t(g.now.snow * 100);
    case F_fog: return int32_t(g.now.fog * 100);
    case F_wind: return int32_t(g.now.wind * 100);
    case F_dark: return int32_t(g.now.dark * 100);
    case F_lara: return int32_t(to_her(e.i));
    case F_wait: return int32_t(g.now.seconds - a.waits);
    case F_armed: return g.now.armed;
    case F_known: return g.world.known ? g.world.known() : 2;
    case F_wanted: return int32_t(100 * wanted(g.now.minute));
    case F_admires: return a.b.admiration;
    case F_envies: return a.b.envy;
    case F_fears_her: return a.b.fear;
    case F_crowd:
        if (e.hood) { if (e.hood->n < 0) look_round(e.i, *e.hood); int n = 0; for (int k = 0; k < e.hood->n; ++k) n += e.hood->one[k].d < 8; return n; }
        return 0;
    case F_is: {
        uint32_t is = a.is;
        is |= w.with >= 0 || follower[size_t(e.i)] >= 0 ? Is_company : Is_alone;
        if (w.extra & walkers::Umbrella) is |= Is_umbrella;
        if (w.extra & walkers::Bag) is |= Is_bag;
        if (g.now.riding) is |= Is_riding;
        if (g.now.dark < .3f && g.now.rain < .02f && g.now.fog < .2f && year::word_of(citizens::day_of_year(int(std::floor(g.now.minute / 1440)))).sky == 'c') is |= Is_sunny;
        return int32_t(is);
    }
    case F_mood: return 1 << a.s.seems;
    case F_courtesy: return person(a.who).courtesy;
    case F_sign: return a.s.sign;
    case F_step: return a.step;
    case F_seen: return int32_t(a.times * 10);
    case F_why: return 1 << why_kind(a.s.why);
    case F_by: if (e.by == -2) e.by = shop_by(e.i, 5.5f); return e.by < 0 ? 0 : 1 << kByTrade[trade(e.by)];
    case F_to: return 1 << w.purpose;
    case F_day: return 1 << almanac::date(citizens::day_of_year(int(std::floor(g.now.minute / 1440)))).weekday;
    default: return 0;
    }
}
bool holds(const Card& c, Eye* e, int roles, bool only_first) {
    for (int k = 0; k < c.conds; ++k) {
        const Cond& q = kCond[c.cond + k];
        if (q.of >= roles || (only_first && q.of)) continue;
        const int32_t v = value(e[q.of], q.what);
        if (!(q.op == 0 ? v < q.v : q.op == 1 ? v > q.v : q.op == 2 ? (v & q.v) != 0 : (v & q.v) == 0)) return false;
    }
    return true;
}
bool busy(const Slot&);                                    // with what has just happened there
bool hushed(int i);
bool free_(int i) {                                         // he can be asked to do something
    if (!there(i)) return false;
    const Slot& a = slot[size_t(i)];
    const uint8_t d = body(i).doing;
    int member;
    if (will::busy(a.who) || focus::town().member(a.who, member)) return false;
    return a.play < 0 && a.tier < 4 && !busy(a) && !on_duty(a.who) && d != walkers::Run && d != walkers::Board && d != walkers::Cower && d != walkers::Away && int(want.citizen) != int(a.who);
}
int find_other(const Other& o, int me, int not_him, Hood& h) {                         // not_him: the second, when a third is looked for
    const auto& w = body(me);
    if (o.how == 1) {
        const int s = w.with >= 0 && w.with != not_him ? w.with : follower[size_t(me)];
        return s >= 0 && s != not_him && free_(s) ? s : -1;
    }
    if (h.n < 0) look_round(me, h);
    int best = -1;
    float least = float(o.near_);
    for (int k = 0; k < h.n; ++k) {
        const Hood::One& q = h.one[k];
        if (q.d >= least || q.i == not_him || !free_(q.i)) continue;
        switch (o.how) {
        case 2: if (!q.t || !(o.ties >> q.t->kind & 1) || q.t->close < 0 || (o.close > -101 && (o.close >= 0 ? q.t->close <= o.close : q.t->close >= -o.close))) continue; break;
        case 3: if (!q.t || q.t->close >= 0) continue; break;
        case 4: if (q.t || any(q.rel) || w.with == q.i || body(q.i).with == me) continue; break;
        case 6: {
            if (!any(q.rel) || (any(o.rel) && !any_of(o.rel, q.rel)) || (any(o.also) && !any_of(o.also, q.rel))) continue;
            if (any(o.two)) {
                uint64_t two[kRelWords] = {};
                if (not_him >= 0) what_to(slot[size_t(not_him)].who, slot[size_t(q.i)].who, two);
                if (!any_of(o.two, two)) continue;
            }
            if (o.nums && !gauged(o, slot[size_t(me)].who, slot[size_t(q.i)].who)) continue;
            break;
        }
        default: break;
        }
        least = q.d;
        best = q.i;
    }
    return best;
}
bool played_near(const Card& c, uint16_t number, float x, float z) {
    if (!c.apart) return false;
    for (const Lately& q : lately) if (q.card == number && g.now.seconds - q.when < c.again && metres(q.x, q.z, x, z) < c.apart) return true;
    return false;
}
int where_he_is(const walkers::Walker& w, int i) {
    if (inside(i)) switch (indoor(i).within) {
    case walkers::AtTable: return W_table;
    case walkers::AtShelf: return W_shelf;
    case walkers::InLine: return W_line;
    case walkers::AtCounter: return W_counter;
    case walkers::StandsThere: return W_floor;
    default: return -1;
    }
    switch (w.doing) {
    case walkers::Walk: case walkers::Hurry: return W_walk;
    case walkers::WaitKerb: return W_kerb;
    case walkers::Queue: return W_stop;
    case walkers::Sit: return W_sit;
    case walkers::Lean: return W_lean;
    case walkers::Browse: return W_stall;
    case walkers::Stand: return W_monument;
    case walkers::Call: return W_phone;
    case walkers::Talk: return W_talk;
    default: return -1;
    }
}

Move plain(int i) {                                         // nothing in particular: he goes on as he feels
    const Slot& a = slot[size_t(i)];
    return {kActNone, a.manner, LookAhead, kNoWhere, 3.2f + 1.8f * share(a.who, tick), 0};
}
uint8_t seated(uint8_t act) {                               // the same on a bench
    using namespace city;
    if (act == ActSit || act == ActSitRead || act == ActSitTalk || (act >= ActTable && act <= ActChairLaugh) || act == ActTableEat || act == ActChairStill) return act;
    if (act == ActTalk || (act >= ActTalkAngry && act <= ActTalkSure) || act == ActPoint || act == ActCalm) return ActChairTalk;
    if (act == ActLaugh || act == ActLaughLow || act == ActLaughLoud || act == ActCheer || act == ActClap) return ActChairLaugh;
    if (act == ActThink || act == ActTouchFace || act == ActScratch) return ActChairThink;
    if (act == ActYawn || act == ActStretch) return ActChairYawn;
    if (act == ActGrief || act == ActCower || act == ActHearNervous || act == ActPace) return ActChairNervous;
    if (act == ActRead || act == ActPapers || act == ActNote) return ActSitRead;
    return ActChairHear;
}
void end_play(int n) {
    Play& p = play[n];
    for (int r = 0; r < p.roles; ++r) {
        const int s = p.slot[r];
        if (!there(s) || slot[size_t(s)].play != n) continue;
        Slot& a = slot[size_t(s)];
        a.play = -1;
        a.rest = g.now.seconds + kCard[p.card].rest * (.6 + .8 * share(a.who, tick));
        call_[size_t(s)] = 1;
    }
    p.on = false;
}
void set_beat(Play& p) {
    const Card& c = kCard[p.card];
    for (int r = 1; r < p.roles; ++r) {                     // for whom nothing is left but to walk on, he is out of it
        bool idle = true;
        for (int k = p.beat; k < c.beats; ++k) { const Do& d = kBeat[c.beat + k].role[r]; idle = idle && d.verb == On && d.act == kActNone && d.manner == 0xFF; }
        const int s = p.slot[r];
        if (idle && there(s) && slot[size_t(s)].play >= 0 && play + slot[size_t(s)].play == &p && slot[size_t(s)].who == p.who[r]) { slot[size_t(s)].play = -1; call_[size_t(s)] = 1; }
    }
    const Beat& b = kBeat[c.beat + p.beat];
    p.until = g.now.seconds + b.lo + (b.hi - b.lo) * share(p.who[0], tick + uint32_t(p.beat));
    if (b.role[0].verb == Go) p.until = g.now.seconds + b.hi;               // until he is there
}
// A lavatory, a sandwich, ten minutes on a bench: he is the better for it, whoever asks him.
void relieve(const Play& p, uint8_t verb, uint8_t act) {
    if (p.place < 0) return;
    const uint8_t kind = g.world.net->places[size_t(p.place)].kind;
    const int t = trade(p.place);
    if (verb == In && (kind == traffic::Pub || kind == traffic::Cafe || kind == traffic::Station || kind == traffic::Hall)) ease_need(p.who[0], g.now.minute, Toilet, -80, kind == traffic::Cafe ? Rest : Comfort, -14);
    if (verb == In && t >= 2 && t <= 7) ease_need(p.who[0], g.now.minute, Food, -58, Money, 3);
    if (act == city::ActSit || act == city::ActChairStill) ease_need(p.who[0], g.now.minute, Rest, -13, Comfort, -26);
}
Move doing(int n, int role) {                               // what this one does in the beat they are at
    Play& p = play[n];
    const Beat& b = kBeat[kCard[p.card].beat + p.beat];
    const Do& d = b.role[role];
    const int i = p.slot[role];
    uint8_t act = d.act;
    if (d.verb == Stop && body(i).doing == walkers::Sit) act = seated(act);
    Move m = {act, d.manner == 0xFF ? slot[size_t(i)].manner : d.manner, LookAhead, kNoWhere, float((std::max)(.15, p.until - g.now.seconds)), p.card};
    switch (d.look) {
    case Gaze_at1: case Gaze_at2: case Gaze_at3: if (d.look - Gaze_at1 < p.roles && d.look - Gaze_at1 != role) { m.look = LookAt; m.at = kSlotAt | p.slot[d.look - Gaze_at1]; } break;
    case Gaze_lara: m.look = LookLara; break;
    case Gaze_it: if (p.it >= 0) { m.look = LookAt; m.at = p.it; } break;
    case Gaze_up: m.look = LookUp; break;
    case Gaze_down: m.look = LookDown; break;
    case Gaze_back: m.look = LookBack; break;
    case Gaze_away: m.look = LookAway; break;
    case Gaze_round: m.look = LookAround; break;
    default: break;
    }
    switch (d.verb) {
    case Go: m.act = city::ActWalk; m.at = p.place >= 0 ? kPlaceAt | p.place : kNoWhere; m.look = LookAhead; break;
    case In: m.act = kActInside; m.at = p.place >= 0 ? kPlaceAt | p.place : kNoWhere; m.look = LookAhead; break;
    case To: m.act = city::ActWalk; m.at = d.to == 9 ? kLaraAt : d.to && d.to <= p.roles ? kSlotAt | p.slot[d.to - 1] : p.it; m.look = LookAhead; break;
    case On: m.as = m.act; m.act = kActNone; break;
    case Back: m.as = m.act; m.act = city::ActWalk; m.at = kBackAt; break;
    case Run: m.act = city::ActFlee; m.at = p.it >= 0 ? p.it : kLaraAt; break;
    default: break;
    }
    return m;
}
bool begin(int i, uint16_t number, const int* who, int32_t it, int32_t place) {
    int n = 0;
    while (n < kPlays && play[n].on) ++n;
    if (n == kPlays) return false;
    const Card& c = kCard[number];
    Play& p = play[n];
    p = Play();
    p.on = true;
    p.card = number;
    p.roles = c.roles;
    p.it = it;
    p.place = place;
    for (int r = 0; r < c.roles; ++r) {
        p.slot[r] = int16_t(who[r]);
        Slot& a = slot[size_t(who[r])];
        p.who[r] = a.who;
        a.play = int16_t(n);
        std::memmove(a.lately + 1, a.lately, sizeof a.lately - sizeof *a.lately);
        a.lately[0] = number;
        if (r) call_[size_t(who[r])] = 1;
    }
    set_beat(p);
    lately[nlately++ % kLately] = {number, px[size_t(i)], pz[size_t(i)], g.now.seconds};
    ++st.played;
    return true;
}
// Whether it can be done within four walls: nobody goes to a bench or across the road from there. Out of the house only by a card made for a room.
bool fits_in(const Card& c, int bucket) {
    bool any_ = false;
    for (int k = 0; k < c.beats; ++k) for (int r = 0; r < c.roles; ++r) {
        const uint8_t v = kBeat[c.beat + k].role[r].verb;
        if (v == Go || v == In || v == Run || (v == Back && (bucket < W_table || bucket > W_floor))) return false;
        any_ = any_ || v == Stop || v == To;
    }
    return any_;
}
// Draws a card for him out of a bucket. eager: how readily, 1 is surely if there is any.
// known: only what two do who are something to each other.
bool draw(int i, int bucket, float eager, int32_t it, bool known = false) {
    Slot& a = slot[size_t(i)];
    struct Hand { uint16_t card; float w; int who[3]; int32_t it, place; } hand[24];
    int n = 0;
    float all = 0;
    Eye e[3];
    Hood hood;
    e[0].i = i;
    e[0].hood = &hood;
    const auto& w = body(i);
    const bool follows = w.with >= 0, deed_ = bucket >= W_deeds;                           // an answer to something, or to her: that is not weighed against habits
    for (int k = kFirst[bucket]; k < kFirst[bucket + 1] && n < 24; ++k) {
        const uint16_t number = kBucket[k];
        const Card& c = kCard[number];
        if (inside(i) && !fits_in(c, bucket)) continue;
        if (known && !(c.roles > 1 && (c.with[0].how == 2 || c.with[0].how == 3 || c.with[0].how == 6 || c.with[1].how == 6))) continue;
        if (c.roles > 1 && a.tier < 2 && !deed_ && to_her(i) > 60) continue;           // whole scenes are for where somebody can see them
        bool again = false;
        for (uint16_t q : a.lately) again = again || q == number;
        if (again && !deed_ && c.rest > 30) continue;
        if (follows && c.roles == 1 && !deed_) {            // who goes with somebody does not stop by himself
            bool stops = false;
            for (int b = 0; b < c.beats; ++b) stops = stops || kBeat[c.beat + b].role[0].verb != On;
            if (stops) continue;
        }
        if (!holds(c, e, c.roles, true)) continue;
        Hand& h = hand[n];
        h = {number, float(c.w), {i, -1, -1}, it, -1};
        bool good = !played_near(c, number, px[size_t(i)], pz[size_t(i)]);
        for (int r = 1; good && r < c.roles; ++r) {
            h.who[r] = find_other(c.with[r - 1], i, r == 2 ? h.who[1] : -1, hood);
            good = h.who[r] >= 0;
            e[r] = Eye();
            e[r].i = h.who[r];
        }
        if (!good || (c.roles > 1 && !holds(c, e, c.roles, false))) continue;
        for (int b = 0; good && b < c.beats; ++b) {
            const Do& d = kBeat[c.beat + b].role[0];
            if ((d.verb == Go || d.verb == In) && h.place < 0) { h.place = spot(i, d.to); good = h.place >= 0; }
            if (d.look == Gaze_it && h.it < 0 && !inside(i)) { if (e[0].by == -2) e[0].by = shop_by(i, 5.5f); if (e[0].by >= 0) h.it = kPlaceAt | e[0].by; }
        }
        if (!good) continue;
        all += h.w;
        ++n;
    }
    if (!n || (eager < 1 && share(a.who, ++drawn) > 1 - std::exp(-all * eager))) return false;
    float at = share(dice(a.who, drawn), ++drawn) * all;
    int k = 0;
    while (k + 1 < n && (at -= hand[k].w) > 0) ++k;
    return begin(i, hand[k].card, hand[k].who, hand[k].it, hand[k].place);
}

// He catches sight of somebody he owes money, of her who was his wife, of the boss: that decides there and then, and once.
constexpr float kComesIn = 25;                              // seconds: so long somebody has just come in
void meets(int i) {
    Slot& a = slot[size_t(i)];
    if (a.play >= 0 || a.group || g.now.seconds < a.rest || !free_(i) || hushed(i)) return;
    const auto& w = body(i);
    const int where = where_he_is(w, i);
    if (where < 0) return;
    Hood h;
    look_round(i, h, false);
    bool fresh = false;
    for (int k = 0; k < h.n; ++k) {
        const Hood::One& q = h.one[k];
        if (!any(q.rel) || q.d > 13 || w.with == q.i || body(q.i).with == i) continue;
        if (inside(i) && inside(q.i) && indoor(i).been > kComesIn && indoor(q.i).been > kComesIn) continue;      // they have sat there together for an hour
        const uint32_t who = slot[size_t(q.i)].who;
        int at = 0;
        while (at < 8 && a.met[at] != who) ++at;
        const bool here = q.d < 6;
        if (at < 8 && (!here || a.close_ >> at & 1)) continue;
        if (at == 8) { at = a.nmet++ % 8; a.met[at] = who; a.close_ &= uint8_t(~(1u << at)); }
        if (here) a.close_ |= uint8_t(1u << at);
        fresh = true;
    }
    if (!fresh) return;
    bool done = draw(i, where, .5f, -1, true);
    if (!done && inside(i)) done = draw(i, w.doing == walkers::Sit ? W_sit : W_stop, .5f, -1, true) || draw(i, W_walk, .5f, -1, true);         // what one does in the street, if it needs no street
    if (done) call_[size_t(i)] = 1;
}

#include "city_mind_alarm.inl"
#include "city_focus_act.inl"
#include "city_mind_shaken.inl"
// ---- the six she might speak to
void choose() {
    struct Mark { int i; float score; } best[kMost + 1];
    int n = 0;
    const Now& q = g.now;
    const float speed = std::hypot(q.vx, q.vz);
    for (int k = 0; k < nnear; ++k) {
        const int i = near_[k];
        if (!there(i)) continue;
        Slot& a = slot[size_t(i)];
        const auto& w = body(i);
        const float dx = w.now.x - q.x, dz = w.now.z - q.z, d = std::hypot(dx, dz) / kM;
        const float sight = (dx * q.lx + dz * q.lz) / (std::max)(std::hypot(dx, dz), 1.f);
        a.gaze = clamp(a.gaze + (sight > .93f && d < 22 ? .27f : -.18f), 0.f, 3.f);
        if (d > 20 || w.doing == walkers::Run || w.doing == walkers::Board || w.doing == walkers::Cower || person(a.who).age < 4) { a.score = 0; continue; }
        float s = 42 * (1 - d / 20) * (1 - d / 20) + 18;
        if (speed > .3f * kM) s += 16 * clamp((dx * q.vx + dz * q.vz) / (std::max)(std::hypot(dx, dz) * speed, 1.f), -.4f, 1.f);
        s += 8 * a.gaze + (a.b.talks ? 12.f : 0.f) + (a.of_her ? 6.f : 0.f) + .10f * a.s.stress + (want.citizen == a.who ? 60.f : 0.f);
        if (why_kind(a.s.why) == WhyDeed) s += 8;
        if (a.chosen >= 0) s *= 1.18f;                      // not a new face at every step
        a.score = s;
        int at = n < kMost ? n++ : kMost;
        for (; at > 0 && best[at - 1].score < s; --at) if (at < kMost) best[at] = best[at - 1];
        if (at < kMost) best[at] = {i, s};
    }
    for (int k = 0; k < nsix; ++k) if (there(six[k])) { Slot& a = slot[size_t(six[k])]; if (a.tier == 3) a.tier = 2; }
    int was[kMost];
    std::memcpy(was, six, sizeof was);
    const int many = nsix;
    nsix = n;
    for (int k = 0; k < n; ++k) {
        six[k] = best[k].i;
        Slot& a = slot[size_t(six[k])];
        if (a.chosen < 0) a.chosen = q.seconds;
        a.tier = as_who(a.who) == q.with || (q.talking && a.who == q.with) ? 4 : 3;
    }
    for (int k = 0; k < many; ++k) {
        bool still = false;
        for (int j = 0; j < n; ++j) still = still || six[j] == was[k];
        if (!still && there(was[k])) slot[size_t(was[k])].chosen = -1;
    }
}
void nearest() {
    struct Far { float d; int i; };
    static std::vector<Far> all;
    all.clear();
    for (size_t k = 0; k < px.size(); ++k) {
        if (slot[k].who == ~0u) continue;
        if (zone(int(k)) != g.now.room) { if (slot[k].tier > 1) { slot[k].tier = 1; slot[k].chosen = -1; } continue; }
        const float dx = px[k] - g.now.x, dz = pz[k] - g.now.z, d = dx * dx + dz * dz;
        if (d < 50 * kM * 50 * kM) all.push_back({d, int(k)}); else if (slot[k].tier > 1) { slot[k].tier = 1; slot[k].chosen = -1; }
    }
    const size_t n = (std::min)(all.size(), size_t(kNear));
    std::partial_sort(all.begin(), all.begin() + std::ptrdiff_t(n), all.end(), [](const Far& a, const Far& b) { return a.d < b.d; });
    for (size_t k = n; k < all.size(); ++k) if (slot[size_t(all[k].i)].tier > 1) { slot[size_t(all[k].i)].tier = 1; slot[size_t(all[k].i)].chosen = -1; }
    nnear = int(n);
    for (size_t k = 0; k < n; ++k) { near_[k] = all[k].i; Slot& a = slot[size_t(all[k].i)]; if (a.tier < 2) { a.tier = 2; a.looked = -1e9; } }
}

// ---- the director: now and then somebody has a reason to come up to her, and never more than one in six minutes
void direct() {
    if (g.now.armed || focus::town().active()) { if (want.citizen != kNobody) errand_done(false); return; }
    const Now& q = g.now;
    if (want.citizen != kNobody) {
        const int i = slot_of(want.citizen);
        if ((!*want.purpose ? false : q.armed || q.riding || q.busy) || !there(i) || q.seconds > want_until || slot[size_t(i)].s.mood == Afraid) { errand_done(false); return; }
        if (want_state == 1 && to_her(i) < 2.6f) { want_state = 2; want_until = q.seconds + 14; call_[size_t(i)] = 1; }
        return;
    }
    // A constable who sees somebody they are looking for goes up to her, whatever else he had in mind. He is civil about it.
    if (q.seconds > want_police && !q.riding && !q.talking && wanted(q.minute) > .24f) {
        want_police = q.seconds + 6;
        int nearest_ = -1;
        float least = 70;
        for (size_t i = 0; i < size_t(outside_); ++i) if (slot[i].who != ~0u && person(slot[i].who).flags & Police && to_her(int(i)) < least && !inside(int(i)) && free_(int(i))) { least = to_her(int(i)); nearest_ = int(i); }
        if (nearest_ >= 0) {
            want = {slot[size_t(nearest_)].who, uint32_t(WhyDeed) << 28 | (wanted_for(q.minute) & 0x0FFFFFFFu), q.seconds};
            want_state = 1;
            want_until = q.seconds + 50;
            want_police = q.seconds + 200;
            call_[size_t(nearest_)] = 1;
            return;
        }
    }
    int willing[kNear],n=0;
    for(int k=0;k<nnear;++k) {
        const int i=near_[k];
        if(i>=outside_ || !free_(i) || (slot[size_t(i)].is&Is_late)) continue;
        const auto& p=body(i).now;
        const float dx=p.x-q.ex,dz=p.z-q.ez;
        if(dx*q.lx+dz*q.lz>0 && to_her(i)<27) willing[n++]=i;
    }
    if(will::direct(willing,n,!q.busy && !q.talking && !q.riding)) return;
    if (q.seconds < want_next || q.riding || q.armed || q.talking || q.busy) return;
    Promise_ due[8];
    const int promised_ = promises(due, 8);
    Waiting wait[16];
    const int waits = g.world.waits ? g.world.waits(wait, 16) : 0;
    int best = -1;
    float most = 0;
    const char* purpose = "";
    uint32_t why = 0;
    for (int k = 0; k < nnear; ++k) {
        const int i = near_[k];
        if (!free_(i) || inside(i) || body(i).with >= 0 || slot[size_t(i)].is & (Is_child | Is_teen | Is_late | Is_fears)) continue;
        const Slot& a = slot[size_t(i)];
        const float d = to_her(i);
        if (d < 3 || d > 15) continue;
        const Person p = person(a.who);
        float w = 0;
        uint32_t y = 0;
        for (int j = 0; j < promised_; ++j) if (due[j].citizen == a.who && std::fabs(q.minute - due[j].due) < 400) { w = 90; y = uint32_t(WhyDeed) << 28; }
        for (int j = 0; j < waits; ++j) if (wait[j].citizen == a.who && wait[j].why >= 1 && wait[j].why <= 3 && q.minute >= wait[j].from && q.minute <= wait[j].to) { w = 96; y = uint32_t(WhyDeed) << 28; }
        if (a.b.debt > 8 && a.b.liking > 0) { const float v = 30.f + a.b.debt; if (v > w) { w = v; y = uint32_t(WhyDeed) << 28; } }
        News v[6];
        for (int j = 0, n = heard(a.who, q.minute, v, 6); j < n; ++j) {
            Deed e;
            if (!v[j].hops || !deed_of(v[j].deed, e) || e.who != kLara || q.minute - e.minute > 4 * 1440) continue;
            const float u = 18.f + .3f * e.size + .2f * p.tal - .1f * p.pri;
            if (u > w) { w = u; y = uint32_t(WhyDeed) << 28 | (v[j].deed & 0x0FFFFFFFu); }
        }
        if (a.s.stress > 50 && why_kind(a.s.why) == WhyMatter && p.tal + p.war > 90 && a.b.trust >= 0) { const float u = .7f * a.s.stress + (a.of_her ? 14.f : 0.f); if (u > w) { w = u; y = a.s.why; } }
        const char* goal = why_kind(y) == WhyMatter ? "ask_her_help" :
            a.b.debt > 8 && a.b.liking > 0 ? "thank" : "tell_her";
        if (a.b.liking < -12 && a.b.talks && q.minute-a.b.last < 1440) {
            Memory m[6];
            for(int j=0,n=memories(a.who,q.minute,m,6);j<n;++j){
                Deed hit{};
                if(deed_of(m[j].deed,hit) && hit.who==kLara && hit.to==as_who(a.who) &&
                   harmful(hit.kind) && q.minute-hit.minute<1440){
                    goal="take_it_up"; w=35.f-a.b.liking;
                    y=uint32_t(WhyDeed)<<28 | (m[j].deed & 0x0FFFFFFFu);
                    break;
                }
            }
        }
        if (!std::strcmp(goal,"tell_her") && !why_what(y) && w>0) goal="say_hello";
        if (!a.b.talks && !std::strcmp(goal,"tell_her")) continue;
        if (why_kind(y)==WhyMatter && a.b.trust<=20) continue;
        if(a.b.talks && g.world.dispute){
            if(const uint32_t account=g.world.dispute(a.who);account && w<70){
                y=uint32_t(WhyDeed)<<28 | (account & 0x0FFFFFFFu);
                goal="you_said";w=70;
            }
        }
        if (w<=0) continue;
        if (g.world.approach) w=g.world.approach(a.who,goal,int(w));
        if (w > most) { most = w; best = i; why = y; purpose=goal; }
    }
    want_next = q.seconds + 5;
    if (best < 0) return;
    want = {slot[size_t(best)].who, why, q.seconds, purpose};
    want_state = 1;
    want_until = q.seconds + 40;
    want_next = q.seconds + 600;
    call_[size_t(best)] = 1;
}
}

namespace {
// How far it has come with him: a sign, a polite word, a firm one, he goes, his voice, worse. Never two steps at once, for one
// shove is one; only what is grave skips one. And most of those who would shout by now have gone instead.
void step_on(int i, uint8_t group, uint8_t part, uint32_t deed) {
    Slot& a = slot[size_t(i)];
    const Person p = person(a.who);
    Felt f;
    traces(a.who, p, g.now.minute, f);
    a.times = f.times;
    a.s = state(a.who, g.now.minute);
    const int shows = (std::max)(a.s.shown[Anger], uint8_t(.8f * a.s.shown[Fear])), would = shows < kSign ? 0 : shows < kPlain ? 1 : shows < 36 ? 2 : shows < kLoud ? 3 : shows < kBeside + 14 ? 4 : 5;
    const bool grave = is_grave(group);
    int step = (std::min)(would, int(f.times + .3f) + (grave ? 1 : 0));
    if (step >= 4 && share(a.who, deed) < .30f + .005f * float(p.courtesy)) step = 3;
    if (step == 5 && (p.agg < 70 || p.courtesy > 50)) step = 4;
    a.step = uint8_t((std::max)(step, part ? 0 : 1));
}
}
int zone(int i) { return inside(i) && inmates_ ? indoor(i).room : -1; }
int zone_of(const Deed& d) {
    if (d.who == kLara || d.to == kLara) return g.now.room;
    for (uint32_t c : {d.who, d.to}) if (c != kNobody && c != kLara) if (const int s = slot_of(as_citizen(c)); s >= 0) return zone(s);
    return -1;
}
void react(int i, uint8_t group, uint8_t part, uint32_t deed, const Deed& d, float far_) {
    if (!group || size_t(i) >= slot.size()) return;
    Slot& a = slot[size_t(i)];
    if (on_duty(a.who)) return;
    if (part && there(i) && !inside(i)) fight::witness(a.who,d,part == 1,far_); // FEEL
    const bool grave = d.kind == Killed || d.kind == Shot || (d.kind == KnockedDown && lies_there != ~0u);
    if (grave && inside(i)) { if (there(i) && part < 2) shaken(i, deed); return; }
    if (grave) { if (there(i)) startles(i, part, deed, d, far_); return; }
    if (busy(a)) return;
    if (a.play >= 0 && (part != 0 || play[a.play].card == 0)) { if (part) return; }
    if (a.play >= 0) end_play(a.play);
    a.deed = deed;
    a.group = group;
    a.part = part;
    a.since = g.now.seconds + (part ? .25 + .9 * share(body(i).id, deed) : .05);        // it takes a moment to sink in
    a.looked = -1e9;
}
int card_value(int i,int field) {
    Hood h;
    Eye e{i,-2,&h};
    return value(e,uint8_t(field));
}
int around(int i,float reach,bool (*accept)(int,void*),void* data) {
    return find_place(px[size_t(i)],pz[size_t(i)],reach,[&](int p){return accept(p,data);});
}
void wake_will(int i) { if(there(i)) call_[size_t(i)]=1; }
bool available(int i) { return there(i) && slot[size_t(i)].who==body(i).id; }
const int* nearby(int& n) { n=nnear;return near_; }
void street_event(uint32_t number, const Deed& d) {
    if (d.kind == Shot && g.now.room < 0) fight::volley(d.x,d.z,d.who); // FEEL
    street_deed(number,d);
}
void act_open() {
    fight::clear_feelings(); // FEEL
    focus::town() = {};
    for(auto& watch_:sights) watch_={};
    next_focus = 0;
    will::reset();
    outside_ = g.world.folk ? g.world.folk->size() : 0;
    inside_ = 0;
    inmates_ = g.world.folk && g.world.indoors ? g.world.indoors(inside_) : nullptr;
    if (!inmates_) inside_ = 0;
    const size_t n = size_t(outside_ + inside_);
    room_slot.assign(g.n, int16_t(-1));
    slot.assign(n, Slot());
    px.assign(n, 1e9f);
    pz.assign(n, 1e9f);
    call_.assign(n, 0);
    follower.assign(n, int16_t(-1));
    kids.assign(n, 0);
    for (Alarm& q : alarm_) q = Alarm();
    for (Play& p : play) p = Play();
    for (Lately& q : lately) q = Lately();
    nlately = tick = drawn = 0;
    nnear = nsix = 0;
    want = Errand();
    want_next = 240;
    want_police = 20;
    want_state = 0;
    acts_.who = kNobody;
    // the places by cell
    const auto& at = g.world.net->places;
    std::vector<std::vector<uint16_t>> in_(size_t(kSide * kSide));
    for (uint32_t p = 0; p < at.n; ++p) {
        const int cx = int(at[p].x / (traffic::kBlock * kCell)), cz = int(at[p].z / (traffic::kBlock * kCell));
        if (cx >= 0 && cx < kSide && cz >= 0 && cz < kSide && at[p].kind != traffic::Home) in_[size_t(cx * kSide + cz)].push_back(uint16_t(p));
    }
    cell_first.assign(1, 0);
    cell_list.clear();
    for (const auto& v : in_) { cell_list.insert(cell_list.end(), v.begin(), v.end()); cell_first.push_back(uint16_t(cell_list.size())); }
}
void act_step(const Now& n) {
    int in = 0;
    if (g.world.folk) inmates_ = g.world.indoors ? g.world.indoors(in) : nullptr;
    if (!inmates_) in = 0;
    if (!g.world.folk || slot.size() != size_t(g.world.folk->size() + in) || in != inside_) { if (g.world.folk) act_open(); return; }
    ++tick;
    const int many = int(slot.size());
    for (int i = outside_; i < many; ++i) if (const uint32_t c = slot[size_t(i)].who; c < room_slot.size() && c != body(i).id && room_slot[c] == i) room_slot[c] = -1;
    for (int i = outside_; i < many; ++i) if (const auto& w = body(i); w.doing != walkers::Away && w.id < room_slot.size()) room_slot[w.id] = int16_t(i);
    int first = 0;
    const auto touch = [&](int i) {
        const auto& w = body(i);
        Slot& a = slot[size_t(i)];
        if (gone(w)) { px[size_t(i)] = pz[size_t(i)] = 1e9f; follower[size_t(i)] = -1; if (a.who != ~0u) { if (a.play >= 0) end_play(a.play); if (inside(i) && a.who < room_slot.size() && room_slot[a.who] == i) room_slot[a.who] = -1; a = Slot(); } return; }
        px[size_t(i)] = w.now.x;
        pz[size_t(i)] = w.now.z;
        int16_t& after_him = follower[size_t(i)];
        if (after_him >= 0 && (gone(body(after_him)) || body(after_him).with != i)) after_him = -1;
        if (w.with >= 0 && follower[size_t(w.with)] < i) follower[size_t(w.with)] = int16_t(i);
        const uint8_t at = uint8_t(where_he_is(w, i) + 1);
        if (at != a.at) { a.at = at; a.waits = n.seconds; }
        // The near ones four times a second, everybody within thirty metres once in four, the others once in eight; whoever is new or has just been
        // touched at once. Whom he meets is asked every four seconds as far as one can see it.
        const bool fresh = a.who != w.id || a.looked < 0;
        if (!fresh && (tick + uint32_t(i)) % (a.tier > 1 ? 8u : 120u)) return;
        const float dx = w.now.x - n.x, dz = w.now.z - n.z, d2 = dx * dx + dz * dz;
        const bool whole = fresh || a.tier > 1 || d2 < 30 * kM * 30 * kM || (tick + uint32_t(i)) % 240 == 0;
        // After a jump across the town everybody is new: a few at a time, or the picture stops for it.
        if (fresh && a.tier < 2 && ++first > 60) { if (a.who != w.id) { if (a.play >= 0) end_play(a.play); a = Slot(); } return; }
        if (a.play >= 0 && a.who != w.id) end_play(a.play);
        if (whole) look(i);
        if (a.tier < 2 ? whole || d2 < 90 * kM * 90 * kM : (tick / 8 + uint32_t(i)) % 3 == 0) meets(i);
    };
    // Going through all of them is only going through memory, and that is what costs on a PC that has much to do: a quarter of them each step,
    // and those round her every time.
    for (int i = int((4u - (tick & 3u)) & 3u); i < many; i += 4) touch(i);
    for (int k = 0; k < nnear; ++k) if (const int i = near_[k]; i < many && ((tick + uint32_t(i)) & 3u)) touch(i);
    alarm_step(n);
    if (tick % 8 == 1) nearest();
#ifdef FOCUSROOM_TIME
    auto before = std::chrono::steady_clock::now();
#endif
    street_step(n);
    will::step();
    fight::nearby(near_,nnear,call_.data()); // FEEL
#ifdef FOCUSROOM_TIME
    focus_elapsed(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now()-before).count());
#endif
    if (tick % 8 == 5) choose();
    if (tick % 15 == 3) direct();
    // A scene whose people have gone their ways is over.
    for (int k = int(tick % 8); k < kPlays; k += 8) {
        Play& p = play[k];
        if (!p.on) continue;
        bool good = n.seconds < p.until + 3;
        for (int r = 0; good && r < p.roles; ++r) good = there(p.slot[r]) && slot[size_t(p.slot[r])].who == p.who[r] && body(p.slot[r]).doing != walkers::Run;
        if (!good) end_play(k);
    }
    st.watched = many;
    st.near_ = nnear;
}
size_t act_bytes() {
    return slot.size() * sizeof(Slot) + px.size() * 11 + sizeof play + sizeof lately + (cell_first.size() + cell_list.size()) * 2 + sizeof kCard + sizeof kCond + sizeof kBeat + sizeof kBucket;
}
}

using namespace in;
int bodies() { return g.on ? outside_ + inside_ : 0; }
const walkers::Walker& body(int i) { return i < outside_ ? (*g.world.folk)[i] : indoor(i).w; }
bool indoors(int i) { return zone(i) >= 0; }
int first_indoor() { return outside_; }
bool out_on_duty(uint32_t citizen) { return on_duty(citizen); }
int slot_of(uint32_t c) {
    const int s = g.world.folk ? g.world.folk->slot_of(c) : -1;
    return s >= 0 || c >= room_slot.size() ? s : int(room_slot[c]);
}
int candidates(Candidate* out, int most) {
    const int n = (std::min)(most, nsix);
    int m = 0;
    for (int k = 0; k < n; ++k) if (there(six[k])) { const Slot& a = slot[size_t(six[k])]; out[m++] = {a.who, a.score, a.chosen}; }
    return m;
}
void show_way(uint32_t citizen,int place) {
    will::begin(citizen,"take_her_there","",will::Weights,will::Talk,{},place);
}
Move move(int i, double) {
    if (!g.on || !there(i)) return {kActNone, 0, LookAhead, kNoWhere, 2, 0};
    if (slot[size_t(i)].who != body(i).id) return {kActNone, 0, LookAhead, kNoWhere, .2f, 0};           // somebody else has just come there
    ++st.moves;
    Slot& a = slot[size_t(i)];
    call_[size_t(i)] = 0;
    const auto& w = body(i);
    Move duty;
    if (g.world.duty && g.world.duty(i, a.who, duty)) { if (a.play >= 0) end_play(a.play); a.al = 0; a.group = 0; will::stop(a.who,will::Interrupted); return duty; }
    Move scene;
    // FEEL: keep families together and leave the rescue and the telephone to the people cast for them.
    if (!inside(i) && fight::reaction(i,scene,a.al && (a.lot == LChild || a.lot == LHelp || a.lot == LCall || a.lot == LKeep))) {
        if (a.play >= 0) end_play(a.play);
        a.group = 0;
        if (const Alarm* q = alarm_of(a.al); q && !lies(*q)) a.phase = PGone;
        will::stop(a.who,will::Interrupted);
        return scene;
    }
    if (!will::role(a.who) && focus::town().move(a.who, scene)) {
        fight::tending(a.who,scene); // FEEL
        if (a.play >= 0) end_play(a.play);
        a.group = 0;
        if (a.al) a.phase = PGone;
        will::stop(a.who,will::Interrupted);
        scene.manner = a.manner;
        return scene;
    }
    if ((a.shaken && out_of_here(i, scene)) || (a.play < 0 && alarmed(i, scene))) {
        if (want.citizen == a.who) errand_done(false);
        will::stop(a.who,will::Interrupted);
        return scene;
    }
    if (will::move(a.who,scene)) {
        if(a.play>=0) end_play(a.play);
        a.group=0;
        scene.manner=a.manner;
        return scene;
    }
    if (const Perform* p = performing(a.who)) {
        const double in_ = g.now.seconds - acts_.from;
        const bool first = in_ < p->first;
        return {first ? p->act : p->then, p->manner, p->look, kNoWhere, float((std::max)(.1, (first ? p->first : p->seconds) - in_)), 0};
    }
    if (a.tier == 4) return {kActNone, a.manner, LookLara, kNoWhere, .5f, 0};
    if (want.citizen == a.who) {                            // he has come to say something
        if (want_state == 1) return {city::ActWalk, city::MannerPlain, LookLara, kLaraAt, 2, 0};
        if (person(a.who).flags & Police && wanted(g.now.minute) > .1f) return {uint8_t(share(a.who, uint32_t(g.now.seconds / 3)) < .6f ? city::ActTalkSure : city::ActHearSure), city::MannerPlain, LookLara, kNoWhere, 2, 0};
        return {uint8_t(want.why && why_kind(want.why) == WhyMatter ? city::ActTalkNervous : city::ActTalkRelaxed), a.manner, LookLara, kNoWhere, 2, 0};
    }
    if (a.group && a.play < 0) {                            // it has just happened: that comes first
        if (g.now.seconds < a.since) return {kActNone, a.manner, LookAt, kDeedAt | int32_t(a.deed & 0xFFFFFF), float(a.since - g.now.seconds) + .02f, 0};
        const uint8_t group = a.group;
        a.group = 0;
        step_on(i, group, a.part, a.deed);
        if (g.now.seconds - a.since < 5) draw(i, W_deeds + a.part * Groups_ + group, 1, kDeedAt | int32_t(a.deed & 0xFFFFFF));
    }
    if (a.play >= 0) {
        const int n = a.play;
        Play& p = play[n];
        const Card& c = kCard[p.card];
        int role = 0;
        while (role < p.roles && p.slot[role] != i) ++role;
        const uint8_t verb = kBeat[c.beat + p.beat].role[0].verb;
        // Time for the next beat: the time is up, or he who walked has got there.
        if (g.now.seconds >= p.until - .05 || (role == 0 && (verb == Go || verb == To) && g.now.seconds > p.until - 1e3 && w.arrived)) {
            relieve(p, verb, kBeat[c.beat + p.beat].role[0].act);
            if (++p.beat >= c.beats) { end_play(n); return plain(i); }
            set_beat(p);
            for (int r = 0; r < p.roles; ++r) if (r != role) call_[size_t(p.slot[r])] = 1;
        }
        return doing(n, role);
    }
    const int where = where_he_is(w, i);
    if (where >= 0 && g.now.seconds >= a.rest && !hushed(i) && draw(i, where, where == W_walk ? .0042f : .014f, -1)) return doing(a.play, 0);
    Move m = plain(i);
    if (a.al && a.phase == PGone) if (const Alarm* q = alarm_of(a.al)) {       // he goes past, on the far side, and looks
        const float d = metres(px[size_t(i)], pz[size_t(i)], q->x, q->z);
        // Who was there does not go on to buy apples round the corner of it; a child is not led past.
        m.off = a.lot == LChild ? 7.f : a.lot == LPass || a.lot == LOff ? 4 * share(a.who, q->deed ^ 0x91) : 1.5f + 5 * share(a.who, q->deed ^ 0x91);
        if (d > 55) a.al = 0;
        else if (d < 24 && lies(*q)) { m.seconds = 1.5f; if (share(a.who, uint32_t(g.now.seconds / 2.5)) < .6f) { m.look = LookAt; m.at = kDeedAt | int32_t(q->deed & 0xFFFFFF); } if (m.manner == city::MannerMerry || m.manner == city::MannerStrolling) m.manner = city::MannerPlain; return m; }
    }
    if (a.tier > 1 && to_her(i) < 7 && share(a.who, uint32_t(g.now.seconds / 9)) < .3f) m.look = LookLara;             // one looks at who comes along
    return m;
}
bool recognises(int i, uint8_t how) {
    if (g.now.armed || focus::town().bad_day == int(g.now.minute / 1440) || focus::town().active()) return false;
    if (!g.on || !there(i) || !how || how > 8 || !free_(i) || slot[size_t(i)].group || (body(i).with >= 0 && how != 3)) return false;
    if (!draw(i, W_deeds + 3 * Groups_ + how - 1, 1, -1)) return false;
    call_[size_t(i)] = 1;
    return true;
}
const char* card_name(uint16_t n) { return n < kCards ? kCard[n].name : ""; }
int cards() { return kCards - 1; }
int tier(uint32_t c) {
    const int i = g.on && g.world.folk ? slot_of(c) : -1;
    return there(i) ? slot[size_t(i)].tier : 0;
}
bool where_is(int32_t at, float& x, float& z) {
    if (at == kLaraAt) { x = g.now.x; z = g.now.z; return true; }
    if (at < 0) return false;
    if ((at & will::mark)==will::mark && !(at & 0x800000)) return will::point(at,x,z);
    if ((at & focus::mark) == focus::mark) return focus::town().point(at,x,z);
    if ((at & fight::origin) == fight::origin) return fight::place(at,x,z); // FEEL
    if (at & kDutyAt) return g.world.point && g.world.point(at & 0xFFFFFF, x, z);
    if (at & kDeedAt) {
        Deed d;
        if (!deed_of((uint32_t(at) & 0xFFFFFF), d)) return false;
        x = d.x; z = d.z;
        return true;
    }
    const int n = at_number(at);
    if (at & kSlotAt) { if (!there(n)) return false; x = px[size_t(n)]; z = pz[size_t(n)]; return true; }
    if (at & kPlaceAt && uint32_t(n) < g.world.net->places.n) { x = g.world.net->places[size_t(n)].x; z = g.world.net->places[size_t(n)].z; return true; }
    return false;
}
void ask_now(uint32_t c) { const int i = slot_of(c); if (there(i)) call_[size_t(i)] = 1; } // BRAWL
const uint8_t* called() { return call_.data(); }
const char* lot_name(int i, int& phase) {
    static const char* const name[] = {"", "ring", "off", "child", "flees", "help", "keep", "phone", "late"};
    phase = g.on && there(i) && slot[size_t(i)].al ? slot[size_t(i)].phase : -1;
    return phase < 0 ? "" : name[slot[size_t(i)].lot];
}
const Shun* shunned(int& n) {
    static Shun list[kAlarms + 5];
    n = 0;
    float her = g.now.armed ? 6.5f : g.now.riding || g.now.room >= 0 ? 0.f : fight::berth(); // FEEL
    for (const Alarm& q : alarm_) {
        if (!q.deed) continue;
        // FEEL: the shooter has put it away. Let help through and let the market refill.
        if (q.hers && metres(q.x,q.z,g.now.x,g.now.z)<60 && (dangerous(q) || g.now.seconds-q.last<19))
            her = (std::max)(her, dangerous(q) ? 5.f : 3.2f);
        if (lies(q)) list[n++] = {q.x, q.z, inner(q) * kM, false};
    }
    if (her > 0) list[n++] = {g.now.x, g.now.z, her * kM, true};
    if (g.world.tapes) n += g.world.tapes(list + n, 4);
    return list;
}
bool rang(uint32_t deed) {
    const Alarm* q = alarm_of(deed);
    return q && q->rang;
}
void leapt() {
    will::reset();
    fight::clear_feelings(); // FEEL
    for(auto& c:focus::town().groups) c.type=nullptr;
    focus::town().shot=-1e6;
    next_focus=0;
    for (Alarm& q : alarm_) q.ends = -1;
}
void taken_away(uint32_t citizen) { for (Alarm& q : alarm_) if (q.deed && q.dead == citizen) q.ends = (std::min)(q.ends, g.now.seconds + 4); }
bool glance(int i, Glance& o) {
    if (!g.on || !there(i)) return false;
    const Slot& a = slot[size_t(i)];
    const auto& w = body(i);
    o = Glance();
    o.citizen = a.who;
    o.state = &a.s;
    o.bond = &a.b;
    o.heard = a.of_her;
    o.late = (a.is & Is_late) != 0;
    o.umbrella = (w.extra & walkers::Umbrella) != 0;
    o.shopping = w.purpose == walkers::ToShop || w.purpose == walkers::ToMarket;
    o.sights = person(a.who).standing == Visits && w.purpose == walkers::ToSee;
    o.lost = w.card && !std::strncmp(kCard[w.card].name, "map_", 4);
    if (inside(i)) { o.outside = zone(i) < 0; o.there = true; o.lost = false; if (a.at == W_line + 1) o.waits = float(g.now.seconds - a.waits); }
    if (a.at == W_stop + 1 || a.at == W_kerb + 1 || a.at == W_monument + 1) o.waits = float(g.now.seconds - a.waits);
    Eye e;
    e.i = i;
    o.warm = float(value(e, F_warm));
    o.place = w.place;
    o.purpose = w.purpose;
    if (!inside(i) && w.place >= 0 && uint32_t(w.place) < g.world.net->places.n) o.there = metres(g.world.net->places[size_t(w.place)].x, g.world.net->places[size_t(w.place)].z, w.now.x, w.now.z) < 2.5f;
    const int s = w.with >= 0 ? w.with : int(follower[size_t(i)]);
    if (there(s)) o.with = slot[size_t(s)].who;
    Hood h;
    look_round(i, h);
    for (int k = 0; k < h.n; ++k) if (h.one[k].t && h.one[k].t->close < 0) o.foe = slot[size_t(h.one[k].i)].who;
    // Of those within four metres the one who weighs most: a debt more than a street in common.
    int most = 0;
    for (int k = 0; k < h.n; ++k) {
        if (h.one[k].d > 4 || !any(h.one[k].rel)) continue;
        int m = 0, heavy = 0;
        const uint64_t* f = g.world.book->between(a.who, slot[size_t(h.one[k].i)].who, m);
        for (int j = 0; j < m; ++j) {
            const citizens::RelRow& r = citizens::relation(citizens::fact(f[j]).rel);
            if (g.world.book->holds(f[j], today())) heavy = (std::max)(heavy, r.family == citizens::FMatters || r.family == citizens::FFollows ? 3 + r.knows : r.knows > citizens::KnownCircle || r.feel[citizens::GWarmth] < 0 ? 4 : 1);
        }
        if (heavy > most) { most = heavy; o.by = slot[size_t(h.one[k].i)].who; }
    }
    return true;
}
const State* seen(int i) { return g.on && there(i) ? &slot[size_t(i)].s : nullptr; }
uint8_t manner(int i) { return g.on && there(i) ? slot[size_t(i)].manner : uint8_t(0); }
void perform(uint32_t c, const Perform& p) {
    // There is one place for it. While she speaks to somebody it is his: whoever brushes past in the market does not take the gesture out of his hands.
    if (p.passing && g.on && g.now.talking && g.now.with != kNobody && c != g.now.with) return;
    acts_.who = c;
    acts_.from = g.now.seconds;
    acts_.p = p;
    const int i = g.on && g.world.folk ? slot_of(c) : -1;
    if (there(i)) call_[size_t(i)] = 1;
}
bool duty(uint32_t citizen) { return on_duty(citizen); }
const Perform* performing(uint32_t c) { return acts_.who == c && g.now.seconds - acts_.from < acts_.p.seconds ? &acts_.p : nullptr; }
const Errand* errand() { return want.citizen != kNobody && want_state == 2 ? &want : nullptr; }
void errand_done(bool spoken) {
    const int i = g.on && g.world.folk && want.citizen != kNobody ? slot_of(want.citizen) : -1;
    if (there(i)) { slot[size_t(i)].rest = g.now.seconds + 60; call_[size_t(i)] = 1; }
    if (!spoken && want.citizen != kNobody) want_next = (std::max)(want_next - 150, g.now.seconds + 120);         // she did not stop for him: another may try sooner
    want = Errand();
    want_state = 0;
}
} }
