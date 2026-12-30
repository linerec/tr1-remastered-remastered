// See city_watch.h.
#include "city_watch.h"
#include "city_brawl.h" // BRAWL

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "city_citizens.h"
#include "city_net.h"
#include "city_people.h"
#include "city_traffic.h"
#include "city_walkers.h"

namespace trmod { namespace watch {
namespace {
constexpr float kM = 434, kWanted = .13f;                  // kWanted: below that they have better things to do
struct Two { const wchar_t *en, *ko, *formal; };             // formal: the Korean of whoever speaks so; null, the same
#include "watch_words.inl"

// Acts the people get from BODY this week, by their numbers; until they are there, what comes nearest.
constexpr uint8_t act_or(int number, uint8_t instead) { return number < int(city::kActs) ? uint8_t(number) : instead; }
constexpr uint8_t kTend = act_or(130, city::ActKneel), kBearFore = 131, kBearAft = act_or(132, city::ActPram), kHoldFore = act_or(133, city::ActStand), kHoldAft = act_or(134, city::ActHandsOn),
                  kHalt = act_or(135, city::ActCalm), kMoveOn = act_or(136, city::ActCalm), kWrites = act_or(137, city::ActNote), kWinded = act_or(153, city::ActBreath);
constexpr bool kShowsStretcher = 132 < int(city::kActs);

enum Role : uint8_t { PcOne, PcTwo, MedicFore, MedicAft, Beat };         // Beat: a constable who was about anyway
enum Doing : uint8_t { Goes, LooksRound, Kneels, Pegs, Guards, Rings, AsksOne, Tends, Fetches, Lifts, Bears, Loads, Home, Follows, Speaks, Runs, Blown, Searches };
struct Officer {
    uint32_t who = ~0u;
    uint8_t role = 0, doing = 0, next = 0;                  // next: what he does when he has got there
    int8_t of = -1;                                         // the case
    float x = 0, z = 0, near_ = 1.2f, pace = 0;             // where he goes
    double since = 0, due = 0, words = 0;
    uint32_t with = ~0u;                                    // whom he asks
    uint8_t tries = 0;
    bool sent = false; // BRAWL
    bool over = false;                                      // straight over the road, as a uniform may
};
constexpr int kCrew = 14, kCases = 3, kPosts = 7;
struct Case {
    bool on = false, alive = false, body = false;
    uint32_t deed = 0, who = ~0u;
    uint8_t kind = 0;
    float x = 0, z = 0, bx = 0, bz = 0, byaw = 0, kx = 0, kz = 0;            // bx: where he lies; kx: the kerb the cars are sent to
    double at = 0, called = -1, sent = -1, lifted = -1, gone = -1, tape_until = 0, last = 0;
    int car[2] = {-1, -1};                                  // police, ambulance
    uint32_t id[2] = {};
    bool came[2] = {}, held[2] = {};
    double out[2] = {};                                     // when they got out
    double moved[2] = {};                                   // when the car last got on
    uint8_t posts = 0, up = 0, asked = 0;
    float px[kPosts] = {}, pz[kPosts] = {};
    uint32_t witness[3] = {~0u, ~0u, ~0u};
};
struct {
    World w;
    bool on = false, mustered = false;
    minds::Now now;
    uint32_t tick = 0;
    Officer crew[kCrew];
    Case cases[kCases];
    std::vector<uint32_t> police, medics;                   // of the book, grown up and fit; sorted
    Stats stats;
} g;
struct {
    State state = Quiet;
    int level = 0, block = -1; // BRAWL
    uint32_t car = 0;
    double send = 0, report = -1e6, fade = 0, block_at = 0;
    float sure = 0;                                         // how certain they are that it is she
    double since = 0, still = 0, away = 0, seen = -1e9, quiet_until = 0, greeted = 0, words = 0, caught = 0, cars_at = -1e9;
    float lx = 0, lz = 0;                                   // where she was last seen
    int officer = -1;                                       // in crew
    uint8_t outcome = 0;                                    // 1 a word, 2 a fine, 3 the station
    bool ran = false;
} law;
struct Bill { int32_t pounds = 0, kind = 0, day = 0; } bill;
struct Line { int16_t day; uint8_t what, spare; };          // what: 1 a death, 2 somebody hurt, 3 a shot, 4 a night, 5 a chase she won, 6 a fine
std::vector<Line> paper;
Said said_;
bool saying = false;

float share(uint32_t a, uint32_t b) { return float(traffic::mix(a * 0x9e3779b1u ^ b * 0x85ebca6bu ^ 0x1D872B41u) >> 8) * (1.f / 16777216.f); }
float metres(float x, float z, float a, float b) { return std::hypot(x - a, z - b) / kM; }
const walkers::Walker* body(uint32_t who) {
    const int s = who == ~0u ? -1 : g.w.folk->slot_of(who);
    return s >= 0 ? &(*g.w.folk)[s] : nullptr;
}
int today() { return int(std::floor((g.now.minute - 240) / 1440)); }
int pick(Key key, uint32_t seed) { const int n = kFirst[key + 1] - kFirst[key]; return kFirst[key] + int(share(seed, key) * float(n)) % n; }
void say(uint32_t who, Key key, uint32_t seed, bool loud = false) {
    const Two& t = kSaid[pick(key, who ^ seed)];
    said_ = {who, t.en, t.formal && (kUniform[key] || g.w.book->manner(who) == 1) ? t.formal : t.ko, loud};
    saying = true;
}
void note(uint8_t what) {
    const Line l = {int16_t(today()), what, 0};
    for (const Line& q : paper) if (q.day == l.day && q.what == what) return;
    if (paper.size() > 60) paper.erase(paper.begin());
    paper.push_back(l);
}
void order(Officer& o, float x, float z, float near_, float pace, Doing then) {
    o.x = x; o.z = z; o.near_ = near_; o.pace = pace;
    o.doing = Goes; o.next = then; o.since = g.now.seconds;
    o.due = g.now.seconds + 60;
    o.over = false;
}
void stay(Officer& o, Doing what, double seconds) { o.doing = what; o.since = g.now.seconds; o.due = g.now.seconds + seconds; }
bool sees(const walkers::Walker& w, float x, float z, float far_) {
    const float d = metres(w.now.x, w.now.z, x, z);
    if (d > far_) return false;
    if (d > 3 && (x - w.now.x) * std::sin(w.now.yaw) + (z - w.now.z) * std::cos(w.now.yaw) < -.17f * d * kM) return false;
    return g.w.net->sees(w.now.x, w.now.z, x, z);
}
bool grown(uint32_t c) { const int a = g.w.book->age(c); return a > 20 && a < 60; }
// One of the station who is not in the picture just now.
uint32_t somebody(const std::vector<uint32_t>& from, uint32_t seed) {
    for (size_t k = 0; k < from.size(); ++k) {
        const uint32_t c = from[(seed + k * 7) % from.size()];
        const walkers::Walker* w = body(c);
        if (minds::gone(c) || (w && metres(w->now.x, w->now.z, g.now.x, g.now.z) < 60)) continue;
        bool busy = false;
        for (const Officer& o : g.crew) busy = busy || o.who == c;
        if (!busy) return c;
    }
    return ~0u;
}
Officer* place_for() { for (Officer& o : g.crew) if (o.who == ~0u) return &o; return nullptr; }
int number(const Officer& o) { return int(&o - g.crew); }
int number(const Case& c) { return int(&c - g.cases); }
void leave(Officer& o) {                                    // his own day goes on from here
    if (o.role != Beat || o.sent) g.w.folk->release(o.who);
    o = Officer();
}

// ---- a case
Case* case_near(float x, float z, float reach) {
    for (Case& c : g.cases) if (c.on && metres(c.x, c.z, x, z) < reach) return &c;
    return nullptr;
}
void begin(uint32_t deed, uint8_t kind, float x, float z) {
    const double now = g.now.seconds;
    if (Case* c = case_near(x, z, 45)) {                    // all of it one thing
        c->last = now;
        if (kind != minds::Shot && c->kind == minds::Shot) { note(kind == minds::Killed ? 1 : 2); c->kind = kind; c->deed = deed; c->x = x; c->z = z; if (c->sent >= 0 && !c->up) c->posts = 0; }
        return;
    }
    Case* c = nullptr;
    for (Case& q : g.cases) if (!q.on) c = &q;
    if (!c) return;                                         // the station has only so many cars
    *c = Case();
    c->on = true;
    c->deed = deed; c->kind = kind;
    c->x = c->bx = x; c->z = c->bz = z;
    c->at = c->last = now;
    note(kind == minds::Killed ? uint8_t(1) : kind == minds::Shot ? uint8_t(3) : uint8_t(2));
}
// The ring of cones: from the middle outwards as far as there is room, never on the carriageway.
void lay_out(Case& c) {
    c.posts = 0;
    const float turn = 6.2832f * share(c.deed, 11);
    for (int k = 0; k < kPosts; ++k) {
        const float a = turn + 6.2832f * float(k) / kPosts, sx = std::sin(a), sz = std::cos(a);
        float r = 0;
        for (float t = 1.2f; t <= 5.6f; t += .4f) {
            const float x = c.x + sx * t * kM, z = c.z + sz * t * kM;
            const int l = g.w.net->lies(x, z);
            if (l < 0 || l & (8 | 16) || !g.w.net->sees(c.x, c.z, x, z)) break;
            r = t;
        }
        if (r < 1.6f) continue;
        c.px[c.posts] = c.x + sx * r * kM; c.pz[c.posts] = c.z + sz * r * kM;
        ++c.posts;
    }
}
const traffic::Vehicle* car_of(const Case& c, int which) {
    if (!g.w.cars || c.car[which] < 0) return nullptr;
    const auto& v = (*g.w.cars)[c.car[which]];
    return v.id == c.id[which] && v.doing != traffic::Nothing ? &v : nullptr;
}
const traffic::Vehicle* parked(const Case& c, int which) {               // it has come, and stands
    const traffic::Vehicle* const v = car_of(c, which);
    return v && g.w.cars->there(c.car[which], c.id[which]) ? v : nullptr;
}
// Where one gets out, and in again. side 0 the kerb's, 1 the other; the ambulance's two behind it. out: just now, even if it only waits in the traffic.
void beside_car(const Case& c, int which, int side, float& x, float& z, float& yaw, bool out = false) {
    if (const traffic::Vehicle* const v = out ? car_of(c, which) : parked(c, which)) {
        const auto& a = traffic::shape(v->kind);
        const float sn = std::sin(v->now.yaw), cs = std::cos(v->now.yaw);
        const float ahead = which ? -(a.base * .5f + a.rear + .9f * kM) : .35f * kM, right = which ? (side ? .45f : -.45f) * kM : (side ? 1.f : -1.f) * (a.half + .5f * kM);
        x = v->now.x + sn * ahead + cs * right; z = v->now.z + cs * ahead - sn * right; yaw = v->now.yaw + (which ? 3.1416f : 0.f);
        return;
    }
    if (!out && c.sent >= 0) { x = c.kx + (side ? .45f : -.45f) * kM; z = c.kz; yaw = 0; return; }          // where it ought to stand by now
    x = c.x; z = c.z; yaw = 0;                              // no car: from round the corner
    for (int k = 0; k < 24; ++k) {
        const float a = 6.2832f * float(k * 7 % 24) / 24, r = (38 + 4 * float(k % 5)) * kM, u = c.x + std::sin(a) * r, v = c.z + std::cos(a) * r;
        const int l = g.w.net->lies(u, v);
        if (l < 0 || l & (8 | 16) || (metres(u, v, g.now.x, g.now.z) < 70 && g.w.net->sees(g.now.x, g.now.z, u, v))) continue;
        x = u; z = v; yaw = a + 3.1416f;
        return;
    }
}
void put_out(Case& c, int which) {                          // the two of them get out
    for (int k = 0; k < 2; ++k) {
        const uint32_t who = somebody(which ? g.medics : g.police, c.deed * 13u + uint32_t(which * 40 + k * 5));
        Officer* const o = who == ~0u ? nullptr : place_for();
        float x, z, yaw;
        beside_car(c, which, k, x, z, yaw, true);
        if (!o || g.w.folk->set_down(who, x, z, yaw) < 0) continue;
        *o = Officer();
        o->who = who;
        o->role = uint8_t(which ? (k ? MedicAft : MedicFore) : (k ? PcTwo : PcOne));
        o->of = int8_t(number(c));
        o->words = g.now.seconds + 4;
        const float turn = c.byaw + (k ? 1.f : -1.f) * 1.5708f;
        if (which) order(*o, c.bx + std::sin(turn) * .8f * kM, c.bz + std::cos(turn) * .8f * kM, .75f, 2.5f, Tends);
        else order(*o, c.x, c.z, k ? 7.5f : 6.2f, c.body && !k ? 2.5f : 1.9f, k ? Rings : LooksRound);
    }
}
void run(Case& c) {
    const double now = g.now.seconds;
    if (c.called < 0) {                                     // somebody has to ring; if nobody has, somebody does it after all, from a window
        if (minds::rang(c.deed) || now - c.at > (c.body ? 55 : 35) + 30 * share(c.deed, 1)) c.called = now;
        return;
    }
    if (c.sent < 0) {
        if (now < c.called + 6 + 7 * share(c.deed, 2)) return;
        c.sent = now;
        c.tape_until = now + 1e6;
        if (!g.w.folk->kerb_for(c.x, c.z, c.kx, c.kz)) { c.kx = c.x; c.kz = c.z; }
    }
    if (!c.posts && !c.up) lay_out(c);
    for (int k = 0; k < 2; ++k) {                           // 0 police, 1 ambulance
        if (c.came[k] && !c.held[k] && car_of(c, k) && g.w.cars->there(c.car[k], c.id[k])) { g.w.cars->hold(c.car[k], 900); c.held[k] = true; }       // it has got there after them
        if (c.came[k] || (k && (!c.body || c.gone >= 0))) continue;
        const bool late = now - c.sent > 110 + 12 * k;
        if (g.w.cars && c.car[k] < 0 && !late && (g.tick + uint32_t(k) * 45) % 90 == 0) {
            c.car[k] = g.w.cars->summon(k ? traffic::Ambulance : traffic::Police, c.kx, c.kz);
            if (c.car[k] >= 0) c.id[k] = (*g.w.cars)[c.car[k]].id;
        }
        const traffic::Vehicle* const v = car_of(c, k);
        if (!v) c.car[k] = -1;
        bool stands = v && g.w.cars->there(c.car[k], c.id[k]);
        if (stands && metres(v->now.x, v->now.z, c.kx, c.kz) > 60) { g.w.cars->send(c.car[k], c.kx, c.kz, true); stands = false; }              // that is not where it was sent
        // Caught in the traffic, or late: they get out where they are and run the rest.
        const float off = v ? metres(v->now.x, v->now.z, c.x, c.z) : 1e9f;
        const bool slow = v && std::fabs(v->speed) < 1.6f * kM;
        if (!slow || c.moved[k] <= 0) c.moved[k] = now;
        // Two constables leave a car that has stood in a jam for twelve seconds, even at the far end of the street; with a bag one waits a little longer.
        // Nobody sits in it with him in sight, only because the first car took the place.
        const bool stuck = !stands && slow && ((now - c.moved[k] > 1.5 && off < 30) || (now - c.sent > 48 && off < 105) || (now - c.moved[k] > (k ? 22 : 12) && off < (k ? 130 : 190)));
        if (!stands && !stuck && !late) continue;
        if (stands) { g.w.cars->hold(c.car[k], 900); c.held[k] = true; }
        else if (!stuck) c.car[k] = -1;
        c.came[k] = true;
        c.out[k] = now;
        put_out(c, k);
    }
    int busy = 0;
    for (const Officer& o : g.crew) busy += o.who != ~0u && o.of == int8_t(number(c));
    if (c.came[0] && !busy && (c.came[1] || !c.body || c.gone >= 0)) {
        if (c.who != ~0u) minds::taken_away(c.who);
        for (int k = 0; k < 2; ++k) if (parked(c, k)) g.w.cars->hold(c.car[k], 1.5f);
        c = Case();
    }
}
uint32_t witness_of(const Case& c, const walkers::Walker& w) {          // somebody who stands in the ring, not a child, not yet asked
    uint32_t best = ~0u;
    float least = 30;
    for (int i = 0; i < g.w.folk->size(); ++i) {
        const auto& q = (*g.w.folk)[i];
        if (q.doing != walkers::Stand || q.with >= 0) continue;
        const float d = metres(q.now.x, q.now.z, w.now.x, w.now.z);
        int phase = 0;
        if (d >= least || !*minds::lot_name(i, phase) || phase != 3 || g.w.book->age(q.id) < 18) continue;
        bool had = false;
        for (uint32_t u : c.witness) had = had || u == q.id;
        for (const Officer& o : g.crew) had = had || o.who == q.id;
        if (!had) { least = d; best = q.id; }
    }
    return best;
}

// ---- what each of them does next, when he has got there or his time is up
void go_home(Officer& o) {
    const Case* const c = o.of >= 0 ? &g.cases[o.of] : nullptr;
    const int which = o.role == MedicFore || o.role == MedicAft;
    if (!c || !parked(*c, which)) { leave(o); return; }
    float x, z, yaw;
    beside_car(*c, which, o.role == PcTwo || o.role == MedicAft, x, z, yaw);
    order(o, x, z, 1.3f, 0, Home);
    o.due = g.now.seconds + 90;
}
Officer* mate(const Officer& o) {
    const uint8_t his = o.role == MedicFore ? MedicAft : o.role == MedicAft ? MedicFore : o.role == PcOne ? PcTwo : PcOne;
    for (Officer& q : g.crew) if (&q != &o && q.who != ~0u && q.of == o.of && q.role == his) return &q;
    return nullptr;
}
void bear(Officer& o, float x, float z, float near_, Doing then) {      // the two with the stretcher between them, he goes ahead
    if (Officer* const m = mate(o)) { g.w.folk->go_with(m->who, o.who); stay(*m, Bears, 90); }
    order(o, x, z, near_, 0, then);
    o.due = g.now.seconds + 80;
}
void next(Officer& o) {
    const double now = g.now.seconds;
    Case* const c = o.of >= 0 && g.cases[o.of].on ? &g.cases[o.of] : nullptr;
    const walkers::Walker* const w = body(o.who);
    if (!w || (!c && o.role != Beat)) { leave(o); return; }
    const auto waits = [&] { o.due = now + 1; if (!mate(o)) go_home(o); };              // the one behind goes when the one ahead goes
    switch (o.doing) {
    case Goes: {
        const Doing what = Doing(o.next);
        const float r = share(o.who, c ? c->deed : 1);
        switch (what) {
        case LooksRound: stay(o, what, 2.6 + 1.2 * r); break;
        case Rings: stay(o, what, 5); break;
        case Kneels: stay(o, what, 34); break;
        case Pegs: stay(o, what, 1.3); break;
        case AsksOne: stay(o, what, 8 + 4 * r); if (body(o.with)) say(o.who, K_ask, o.with); break;
        case Tends:
            stay(o, what, c && c->alive ? 20 + 8 * r : 13 + 5 * r);
            if (o.role == MedicFore && c) say(o.who, c->alive ? K_there : K_room, c->deed);
            break;
        case Fetches: stay(o, what, o.role == MedicFore ? 4 : 30); break;
        case Lifts: stay(o, what, 3.6); if (c) c->lifted = now; if (Officer* const m = mate(o)) stay(*m, what, 30); break;
        case Loads: stay(o, what, 3); if (Officer* const m = mate(o)) stay(*m, what, 30); break;
        case Home: g.w.folk->take_in(o.who); o = Officer(); break;
        case Guards: stay(o, what, 1e6); break;
        case Searches: stay(o, what, 9); break;
        default: stay(o, what, 3); break;
        }
        return;
    }
    // ---- the first constable: looks, kneels if nobody else does, tapes it, stands there
    case LooksRound: case Kneels: case Pegs:
        if (o.doing == LooksRound && c->body && c->gone < 0 && !c->came[1]) { order(o, c->bx + .8f * kM * std::cos(c->byaw), c->bz - .8f * kM * std::sin(c->byaw), .75f, 1.6f, Kneels); return; }
        if (o.doing == Pegs) c->up = uint8_t((std::min)(int(c->posts), c->up + 1));
        if (c->up < c->posts) { order(o, c->px[c->up], c->pz[c->up], .7f, 1.5f, Pegs); o.due = now + 9; return; }
        if (c->posts) order(o, c->px[0], c->pz[0], 1.1f, 0, Guards); else stay(o, Guards, 1e6);
        return;
    // ---- the second: keeps them back, asks who saw it
    case Rings: case AsksOne:
        if (o.doing == AsksOne && o.with != ~0u) {
            if (body(o.with)) say(o.with, c->kind == minds::KnockedDown ? K_saw_car : K_saw, c->deed);
            c->witness[c->asked < 3 ? c->asked : 2] = o.with;
            ++c->asked;
            o.with = ~0u;
        }
        if (c->asked < 3) {
            o.with = witness_of(*c, *w);
            if (const walkers::Walker* const q = body(o.with)) { order(o, q->now.x, q->now.z, 1.25f, 0, AsksOne); o.due = now + 25; return; }
        }
        if (c->posts > 3) order(o, c->px[c->posts / 2], c->pz[c->posts / 2], 1.1f, 0, Guards); else stay(o, Guards, 1e6);
        return;
    // ---- the ambulance people
    case Tends:
        if (o.role == MedicAft) { waits(); return; }
        if (!c->alive) say(o.who, K_gone, c->deed);
        for (Officer* const m : {&o, mate(o)}) if (m) {
            float x, z, yaw;
            beside_car(*c, 1, m->role == MedicAft, x, z, yaw);
            order(*m, x, z, .8f, 1.9f, Fetches);
        }
        return;
    case Fetches: {
        if (o.role == MedicAft) { waits(); return; }
        const Officer* const m = mate(o);
        if (m && m->doing != Fetches && now - o.since < 25) { o.due = now + .5; return; }              // the other one has not come yet
        const float dx = c->bx - w->now.x, dz = c->bz - w->now.z, d = (std::max)(std::hypot(dx, dz), 1.f);
        bear(o, c->bx + dx / d * 1.25f * kM, c->bz + dz / d * 1.25f * kM, .6f, Lifts);
        return;
    }
    case Lifts: {
        if (o.role == MedicAft) { waits(); return; }
        float x, z, yaw;
        beside_car(*c, 1, 0, x, z, yaw);
        bear(o, x, z, .8f, Loads);
        return;
    }
    case Loads:
        if (o.role == MedicAft) { waits(); return; }
        c->gone = now;
        c->tape_until = now + 60 + 50 * share(c->deed, 3) + (c->alive ? 0 : 50);
        for (Officer* const m : {mate(o), &o}) if (m) {
            if (parked(*c, 1)) { g.w.folk->take_in(m->who); *m = Officer(); } else { g.w.folk->go_alone(m->who); leave(*m); }
        }
        if (parked(*c, 1)) g.w.cars->hold(c->car[1], 2.5f);
        return;
    case Bears: o.due = now + 5; if (!mate(o)) { g.w.folk->go_alone(o.who); go_home(o); } return;
    case Blown:                                             // out of breath: one more look where she went, and that was that
        order(o, law.lx, law.lz, 3, 0, Searches);
        o.due = now + 25;
        return;
    case Searches: if (o.role == Beat) leave(o); else stay(o, Guards, 1e6); return;
    default: o.due = now + 1; return;
    }
}
void run(Officer& o) {
    const double now = g.now.seconds;
    const walkers::Walker* const w = body(o.who);
    if (!w || minds::gone(o.who)) { o = Officer(); return; }              // she has gone far away, and with her the picture
    Case* const c = o.of >= 0 && g.cases[o.of].on ? &g.cases[o.of] : nullptr;
    if (o.role != Beat && !c) { leave(o); return; }
    if (o.doing == Follows || o.doing == Speaks || o.doing == Runs) return;               // the law's own: mind_lara()
    if (o.doing == Guards && c) {                           // until it is taken down
        if (now > o.words && o.role == PcTwo) {
            o.words = now + 24 + 20 * share(o.who, uint32_t(now));
            if (metres(w->now.x, w->now.z, g.now.x, g.now.z) < 14) say(o.who, K_crowd, uint32_t(now));
        }
        const bool nothing = !c->body && now - c->sent > 75 && now - c->last > 60;        // a shot, and nobody hurt
        if ((now > c->tape_until || nothing) && (g.tick + uint32_t(number(o)) * 9) % 45 == 0) { c->up = c->posts = 0; c->tape_until = 0; go_home(o); return; }
    }
    if (o.doing == Goes) {
        const float d = metres(w->now.x, w->now.z, o.x, o.z);
        if (d <= o.near_ + .15f || (w->arrived && d < o.near_ + 1.1f)) { o.tries = 0; next(o); return; }
        if (now <= o.due) return;
        if (d < o.near_ + 3 || o.next == AsksOne || o.next == Pegs || o.next == Searches) { next(o); return; }              // near enough, or not worth it
        o.due = now + 30;
        if (++o.tries < 4) return;
        o.tries = 0;
        if (o.role == MedicFore && c && c->gone < 0) c->gone = now;                       // there is no getting there
        if (o.next == Home) leave(o); else go_home(o);
        return;
    }
    if (now >= o.due) next(o);
}

// ---- Lara
bool of_the_police(uint32_t c) { return std::binary_search(g.police.begin(), g.police.end(), c); }
Officer* recruit(int slot) {                                // a constable who comes along is one of them from now on
    const auto& w = (*g.w.folk)[slot];
    for (Officer& o : g.crew) if (o.who == w.id) return &o;
    Officer* const o = place_for();
    if (o) { *o = Officer(); o->who = w.id; o->role = Beat; }
    return o;
}
void calm_down(double quiet) {
    for (Officer& o : g.crew) if (o.who != ~0u && (number(o) == law.officer || o.doing == Runs || o.doing == Follows || o.doing == Speaks)) { if (o.role == Beat) leave(o); else stay(o, Guards, 1e6); }
    law.officer = -1;
    law.state = Quiet;
    law.level = 0; // BRAWL
    law.sure = 0;
    law.quiet_until = g.now.seconds + quiet;
}
void enter(State s) { law.state = s; law.since = g.now.seconds; law.still = law.away = 0; }
void give_chase() {
    if (!law.ran) { minds::deed({minds::kLara, minds::as_who(g.crew[law.officer].who), minds::Chased, g.now.x, g.now.z, g.now.minute, 0}); law.ran = true; }
    law.level = (std::max)(2,law.level); // BRAWL
    enter(Chased);
    law.caught = law.words = 0;
    law.seen = g.now.seconds;
    int runs = 0;
    for (Officer& o : g.crew) {                             // he, and one more if there is one near who has nothing to hold
        const walkers::Walker* const w = body(o.who);
        if (!w || o.role == MedicFore || o.role == MedicAft) continue;
        const bool his = number(o) == law.officer;
        if (!his && (runs > 0 || o.role == PcOne || metres(w->now.x, w->now.z, g.now.x, g.now.z) > 45)) continue;
        runs += !his;
        o.with = ~0u;
        stay(o, Runs, 26 + 16 * share(o.who, 5));
    }
}
bool about_a_car() {
    minds::Deed e;
    return minds::deed_of(minds::wanted_for(g.now.minute), e) && (e.kind == minds::Theft || e.kind == minds::KnockedDown || e.kind == minds::OverPavement || e.kind == minds::WildDrive);
}
void speaks_to(Officer& o, float w, bool ran) {
    law.officer = number(o);
    law.outcome = uint8_t(law.level >= 2 || w > .55f || (ran && w > .3f) ? 3 : w > .17f || ran ? 2 : 1);
    enter(Asked);
    stay(o, Speaks, 1e6);
    say(o.who, law.outcome == 3 ? K_arrest : law.outcome == 1 ? K_warn : about_a_car() ? K_fine_car : K_fine, uint32_t(g.now.seconds));
}
#include "city_brawl_law.inl" // BRAWL
void look_for(float w, float dt) {                          // who sees her, and does he know her by what he has been told?
    int best = -1;
    float least = 1e9f, rate = 0;
    const float far_ = (g.now.dark > .5f ? 22.f : 40.f) * (g.now.fog > .01f ? .5f : 1.f);
    for (int i = 0; i < g.w.folk->size(); ++i) {
        const auto& q = (*g.w.folk)[i];
        if (q.doing == walkers::Away || (q.purpose != walkers::ToWork && !busy_with(q.id)) || !of_the_police(q.id) || minds::gone(q.id)) continue;
        const float d = metres(q.now.x, q.now.z, g.now.x, g.now.z);
        if (d > far_ || !sees(q, g.now.x, g.now.z, far_)) continue;
        bool busy = false, medic = false;
        for (const Officer& o : g.crew) if (o.who == q.id) { busy = o.doing == Kneels || o.role == PcOne; medic = o.role == MedicFore || o.role == MedicAft; }
        if (medic) continue;
        float r = (.05f + .30f * w) * (d < 7 ? 1.6f : d < 18 ? 1.f : .4f);
        if (g.now.armed) r *= 4;
        if (g.now.riding) r *= .35f;
        if (g.now.dark > .5f) r *= .6f;
        for (const Case& c : g.cases) if (c.on && c.asked) r *= 1.7f;              // they have been told what she looks like
        rate += r;
        if (law.level) { law.seen = g.now.seconds; law.lx = g.now.x; law.lz = g.now.z; rate += 1.4f; } // BRAWL
        if (!busy && d < least) { least = d; best = i; }
    }
    law.sure = (std::max)(0.f, (std::min)(1.3f, law.sure + (rate > 0 ? rate * dt : -.05f * dt)));
    Officer* const o = best >= 0 && law.sure >= 1 ? recruit(best) : nullptr;
    if (!o) return;
    law.officer = number(*o);
    law.greeted = law.words = 0;
    law.seen = g.now.seconds;
    law.ran = false;
    o->with = ~0u;
    stay(*o, Follows, 1e6);
    enter(Approached);
    if (law.level >= 2) give_chase(); // BRAWL
}
void mind_lara() {
    search(); // BRAWL
    const double now = g.now.seconds;
    const float dt = .2f, w = law.level ? (std::max)(.145f*law.level,minds::wanted(g.now.minute)) : 0.f; // BRAWL
    if (law.state == Taken) return;
    if (law.state == Quiet || law.state == Sought) {
        law.state = w > kWanted ? Sought : Quiet;
        if (w > kWanted && now >= law.quiet_until && g.now.room < 0) look_for(w, dt); else law.sure = 0;
        return;
    }
    Officer* const o = law.officer >= 0 && g.crew[law.officer].who != ~0u ? &g.crew[law.officer] : nullptr;
    const walkers::Walker* const q = o ? body(o->who) : nullptr;
    if (!q) { law.state = Sought; law.officer = -1; return; } // BRAWL
    const float d = metres(q->now.x, q->now.z, g.now.x, g.now.z), v = std::hypot(g.now.vx, g.now.vz) / kM;
    const bool eyes = g.now.room < 0 && sees(*q, g.now.x, g.now.z, 60);
    const bool level = std::fabs(g.now.y - q->now.y) < 1.7f * kM;                         // not on a roof, not in the harbour
    if (eyes) { law.seen = now; law.lx = g.now.x; law.lz = g.now.z; }
    law.still = v < .5f ? law.still + dt : 0;
    const float going = ((g.now.x - q->now.x) * g.now.vx + (g.now.z - q->now.z) * g.now.vz) / (std::max)(d * kM * kM, 1.f);
    law.away = going > .5f ? law.away + dt : (std::max)(0., law.away - dt * .5);
    switch (law.state) {
    case Approached: case Told:
        if (now - law.seen > 5 || now - law.since > 80) { stay(*o,Blown,2); law.state=Sought; law.officer=-1; return; }
        if (law.level >= 2 && eyes) { give_chase(); return; } // BRAWL
        if (g.now.armed && d < 16) {                        // he keeps his distance, and waits
            if (now > law.words) { law.words = now + 11; say(o->who, K_guns, uint32_t(now), true); }
            law.since = now - 20;
            return;
        }
        if (g.now.busy && d < 9) { law.since = now - 20; return; }                          // one does not interrupt
        if (g.now.riding && d < 9 && v < .8f) {             // nobody is taken along with a car round her
            if (now > law.words) { law.words = now + 13; say(o->who, K_off, uint32_t(now), true); }
            return;
        }
        if (!level && d < 9) { if (now > law.words) { law.words = now + 14; say(o->who, K_down, uint32_t(now), true); } return; }
        if (law.greeted <= 0 && d < 5) { law.greeted = now; say(o->who, K_hello, uint32_t(now)); }
        if (law.greeted > 0 && now - law.greeted > 1.4) {
            if (g.now.riding && d > 14) { calm_down(50); note(5); return; }                // on wheels: they have the number
            if (v > 2.1f && law.away > .9 && d > 4.5f && !g.now.riding) { give_chase(); return; }
            if (law.away > 2.2 && law.state == Approached) { say(o->who, K_stop, uint32_t(now), true); enter(Told); return; }
        }
        if (d < 2.7f && law.still > .9 && eyes && !g.now.riding) speaks_to(*o, w, false);
        return;
    case Asked:
        if (!eyes || !level || (d > 3.6f && v <= 1) || g.now.armed || g.now.riding) { stay(*o, Follows, 1e6); enter(Approached); return; } // BRAWL
        if (d > 3.6f && v > 1) { stay(*o, Follows, 1e6); if (v > 2.1f) { give_chase(); return; } enter(Told); say(o->who, K_stop, uint32_t(now), true); return; }
        if (law.outcome == 3) { if (now - law.since > 6.5) { note(4); enter(Taken); } return; }
        if (now - law.since < 5) return;
        if (law.outcome == 2) { bill = {int(20 + 80 * w) / 10 * 10, about_a_car() ? 1 : 0, today()}; note(6); }
        minds::settled(g.now.minute, law.outcome == 2 ? .3f : .5f);
        calm_down(150);
        return;
    case Chased: {
        bool runs = false, any = eyes, near_ = false;
        for (Officer& k : g.crew) {
            const walkers::Walker* const u = k.doing == Runs ? body(k.who) : nullptr;
            if (!u) continue;
            const float e = metres(u->now.x, u->now.z, g.now.x, g.now.z);
            const bool spotted = g.now.room < 0 && sees(*u,g.now.x,g.now.z,60);
            any = any || spotted; // BRAWL
            if (now >= k.due) { if (e < 30) say(k.who, K_lost, uint32_t(now)); stay(k, Blown, 5); continue; }
            runs = true;
            if (!spotted || e > 1.5f || std::fabs(g.now.y-u->now.y)>kM || g.now.armed || g.now.riding) continue;
            if (law.level>=3 && v>.8f && (e>1.f || law.caught<.85)) { if (e<=1.f) law.caught+=dt; near_=true; continue; } // BRAWL
            near_ = true;
            if ((law.caught += dt) < .5 && v > .8f) continue;                             // a hand on her arm, no more than that
            for (Officer& r : g.crew) if (&r != &k && r.who != ~0u && r.doing == Runs) stay(r, Blown, 4);
            speaks_to(k, w, true);
            return;
        }
        if (!near_) law.caught = 0;
        if (any) { law.seen = now; law.lx = g.now.x; law.lz = g.now.z; }
        if (now > law.words && any) { law.words = now + 8 + 4 * share(o->who, uint32_t(now)); say(o->who, K_run, uint32_t(now), true); }
        if (law.level >= 3 && g.w.cars && now - law.since > 9 && now - law.cars_at > 100) { law.cars_at = now; g.w.cars->summon(traffic::Police, law.lx, law.lz); }            // a car to where she was seen last
        if (!runs || now - law.seen > 6 || (g.now.riding && law.level < 3)) {
            for (Officer& k : g.crew) if (k.who != ~0u && k.doing == Runs) { say(k.who, K_lost, uint32_t(now)); stay(k, Blown, 5); }
            note(5);
            law.officer = -1;
            law.state = Sought;
            law.sure = 0;
            law.quiet_until = now + 3;                     // they have lost her; they go on looking
        }
        return;
    }
    default: return;
    }
}

// ---- the hooks of the minds
bool duty(int slot, uint32_t citizen, minds::Move& m) {
    using namespace city;
    const double now = g.now.seconds;
    for (Officer& o : g.crew) {
        if (o.who == ~0u) continue;
        const double t = now - o.since;
        if (o.with == citizen && o.doing == AsksOne) {      // he who is asked
            m = {uint8_t(t < 2.5 ? ActHearNervous : share(citizen, uint32_t(t / 3)) < .3f ? ActPoint : ActTalkNervous), MannerPlain, minds::LookAt, minds::kSlotAt | g.w.folk->slot_of(o.who), .6f, 0};
            m.up = true;
            return true;
        }
        if (o.who != citizen) continue;
        const auto& w = (*g.w.folk)[slot];
        const int32_t point = minds::kDutyAt | number(o);
        const float to_her = metres(w.now.x, w.now.z, g.now.x, g.now.z);
        m = {ActStand, MannerPlain, minds::LookAhead, minds::kNoWhere, .5f, 0};
        m.into = true;
        const auto walk_to = [&](int32_t at, float x, float z, float pace) {
            m.act = ActWalk;
            m.pace = pace;
            m.manner = MannerBrisk;
            m.up = true;
            // Straight to it over the last few metres; further if it stands in the road, for there no way leads to it.
            const int l = g.w.net->lies(x, z), here = g.w.net->lies(w.now.x, w.now.z);
            const float straight = (l >= 0 && l & 8) || (here >= 0 && here & 8) ? 15.f : 9.5f;
            const float d = metres(w.now.x, w.now.z, x, z);
            const bool seen = d < 48 && g.w.net->sees(w.now.x, w.now.z, x, z);
            // The ways cross a road only where there is a crossing. Whoever sees it on the other side and would have to go round the block does not.
            if (seen && !o.over && d >= straight && g.w.folk->to_go(slot) > 2.2f * d + 14) o.over = true;
            if (seen && (d < straight || o.over)) m.at = at;
            else { m.at = minds::kOffAt | at; m.off = -4.2f; }
        };
        if ((o.doing == Runs || o.doing == Follows) && now - law.seen > .35) { // BRAWL
            o.x=law.lx; o.z=law.lz;
            if (metres(w.now.x,w.now.z,o.x,o.z)<1.8f) { m.act=ActLookRound; m.look=minds::LookAround; }
            else walk_to(point,o.x,o.z,2.6f);
            return true;
        }
        switch (o.doing) {
        case Goes: {
            const float d = metres(w.now.x, w.now.z, o.x, o.z);
            m.seconds = d < 4 ? .2f : .8f;
            if (d <= o.near_ + .15f) { m.look = minds::LookAt; m.at = point; return true; }
            walk_to(point, o.x, o.z, d > 30 && (o.next == Rings || o.next == LooksRound) ? 3.3f : o.pace);         // the last of it they walk: nobody arrives at a run
            if (o.role == MedicFore && (o.next == Lifts || o.next == Loads)) { m.as = kBearFore; m.pace = 1.25f; }
            return true;
        }
        case LooksRound: case Searches: m.act = ActLookRound; m.look = minds::LookAround; return true;
        case Kneels: case Tends:
            m.look = minds::LookAt; m.at = minds::kDutyAt | 32 | number(o);
            m.act = uint8_t(t < 2.2 ? ActKneelDown : now > o.due - 2.2 && (o.doing == Kneels || o.role == MedicFore) ? ActKneelUp : o.doing == Tends ? kTend : ActKneel);
            m.seconds = .25f;
            return true;
        case Pegs: m.act = ActStoop; m.look = minds::LookDown; return true;
        case Rings: m.act = kMoveOn; m.look = minds::LookAt; m.at = minds::kDutyAt | 64 | number(o); return true;
        case Guards: {
            const float r = share(o.who, uint32_t(now / 6));
            m.act = uint8_t(r < .2f ? kMoveOn : r < .34f ? kHalt : r < .5f ? ActLookRound : r < .6f && o.role == PcTwo ? kWrites : ActStand);
            m.look = minds::LookAt; m.at = minds::kDutyAt | 64 | number(o);                // outwards, at those who stand there
            m.seconds = 1.5f;
            return true;
        }
        case AsksOne:
            m.act = uint8_t(t < 1.4 ? ActTalkSure : kWrites);
            if (const int s = o.with != ~0u ? g.w.folk->slot_of(o.with) : -1; s >= 0) { m.look = minds::LookAt; m.at = minds::kSlotAt | s; }
            return true;
        case Fetches: m.act = ActHandsOn; m.look = minds::LookAt; m.at = minds::kDutyAt | 32 | number(o); return true;
        case Lifts: case Loads:
            m.act = o.role == MedicFore ? kHoldFore : kHoldAft; m.seconds = .3f;
            return true;
        case Bears: m.act = minds::kActNone; m.as = kBearAft; return true;
        case Follows:
            m.look = minds::LookLara;
            if (g.now.armed && to_her < 16) {
                if (to_her < 9) { m.act = ActWalk; m.at = minds::kOffAt | minds::kLaraAt; m.off = 11; m.haste = 1; m.up = true; } else m.act = kHalt;
                return true;
            }
            if (to_her < 1.9f) { m.seconds = .3f; return true; }
            walk_to(minds::kLaraAt, g.now.x, g.now.z, law.state == Told ? 2.2f : 1.75f);
            return true;
        case Speaks: m.act = uint8_t(t < 6 ? (law.outcome == 1 ? ActTalkRelaxed : ActTalkSure) : ActStand); m.look = minds::LookLara; return true;
        case Runs: {
            const float tired = float(t / (std::max)(o.due - o.since, 1.));
            if (to_her < (law.level>=3?.88f:1.1f)) { m.look = minds::LookLara; m.seconds = .1f; return true; }
            if (g.now.armed && to_her < (law.level>=4?23:12)) { m.act = law.level>=4?uint8_t(ActPoint):kHalt; m.look = minds::LookLara; return true; }
            // As fast as she for half a minute; those over forty for less.
            walk_to(minds::kLaraAt, g.now.x, g.now.z, (3.55f - .012f * float((std::max)(0, g.w.book->age(o.who) - 28))) * (1.04f - .34f * tired * tired));
            if (law.level>=3) m.reach=.76f; // BRAWL
            m.seconds = .4f;
            return true;
        }
        case Blown: m.act = uint8_t(t < 3.4 ? kWinded : ActStand); m.look = t < 3.4 ? minds::LookDown : minds::LookLara; return true;
        default: return true;
        }
    }
    return false;
}
bool on_duty(uint32_t citizen) {
    for (const Officer& o : g.crew) if (o.who != ~0u && (o.who == citizen || (o.with == citizen && o.doing == AsksOne))) return true;
    return false;
}
// Points by number: an officer's goal; +32 whoever lies there; +64 outwards from the middle, as he sees it.
bool point(int32_t n, float& x, float& z) {
    if ((n & 31) >= kCrew || g.crew[n & 31].who == ~0u) return false;
    const Officer& o = g.crew[n & 31];
    x = o.x; z = o.z;
    if (!(n & 96) || o.of < 0) return true;
    const Case& c = g.cases[o.of];
    if (n & 32) { x = c.bx; z = c.bz; return true; }
    const walkers::Walker* const w = body(o.who);
    if (!w) return false;
    x = 2 * w->now.x - c.x; z = 2 * w->now.z - c.z;
    return true;
}
int tapes(minds::Shun* out, int room) {
    int n = 0;
    for (const Case& c : g.cases) if (c.on && c.up && n < room) out[n++] = {c.x, c.z, 6.6f * kM, false};
    return n;
}
void witness(uint32_t deed, const minds::Deed& d) {
    if (g.on) report_crime(deed,d); // BRAWL
    if (g.on && d.who == minds::kLara && d.kind == minds::WildDrive) note(8);
    if (g.on && d.who == minds::kLara && d.kind == minds::Theft) note(9);
    if (g.on && d.who == minds::kLara && (d.kind == minds::Killed || d.kind == minds::Shot)) begin(deed, d.kind, d.x, d.z);
}
}

// ----
void open(const World& w) {
    close();
    if (!w.book || !w.net || !w.folk || !w.book->ready()) return;
    g.w = w;
    g.on = true;
}
namespace {
void muster() {                                             // who can be sent: as soon as the minds know their trades
    g.mustered = true;
    std::vector<uint32_t> crews;                            // those of the ambulance itself, if the book tells them apart by their dress
    for (int i = 0; i < g.w.book->citizens(); ++i) {
        const uint32_t c = uint32_t(i);
        const uint8_t what = grown(c) ? minds::sent_for(c) : uint8_t(minds::NoTrade);
        if (what == minds::Constable && !std::strncmp(g.w.book->look(c, true), "police", 6)) g.police.push_back(c);
        if (what == minds::FirstAid) { g.medics.push_back(c); if (!std::strcmp(g.w.book->look(c, true), "ambulance")) crews.push_back(c); }
    }
    if (crews.size() > 3) g.medics = crews;
    if (g.medics.size() < 2) g.medics = g.police;           // a file without trades: whoever wears a uniform
    if (g.police.size() < 2) g.on = false;
}
}
void join(minds::World& w) {
    if (!g.on) return;
    w.duty = &duty;
    w.on_duty = &on_duty;
    w.point = &point;
    w.tapes = &tapes;
    w.witness = &witness;
}
void close() {
    g = {};
    law = {};
    saying = false;
}
void step(const minds::Now& n) {
    if (!g.on || !minds::ready()) return;
    const auto a = std::chrono::steady_clock::now();
    g.now = n;
    ++g.tick;
    if (!g.mustered) muster();
    for (Case& c : g.cases) if (c.on) run(c);
    for (Officer& o : g.crew) if (o.who != ~0u) run(o);
    if (g.tick % 6 == 0) mind_lara();
    const float ms = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - a).count();
    g.stats.ms += (ms - g.stats.ms) * .02f;
    g.stats.worst = (std::max)(g.stats.worst * .9995f, ms);
}
namespace {
bool pair_of(const Case& c, const walkers::Walker*& fore, const walkers::Walker*& aft) {
    fore = aft = nullptr;
    for (const Officer& o : g.crew) {
        if (o.who == ~0u || o.of != int8_t(number(c))) continue;
        if (o.role == MedicFore) fore = body(o.who);
        if (o.role == MedicAft && (o.doing == Bears || o.doing == Lifts || o.doing == Loads)) aft = body(o.who);
    }
    return fore && aft;
}
}
int pursuit() { return g.on && law.state!=Taken ? law.level : 0; } // BRAWL
bool searching() { return law.level && g.now.seconds-law.seen>1; }
uint32_t pursuer() { return law.officer>=0 && law.state>=Approached && law.state<Taken ? g.crew[law.officer].who : ~0u; }
int things(Thing* out, int room) {
    int n = 0;
    if (const auto* v=block()) for (int j=-4;j<=4 && n<room;++j) { // BRAWL
        const float x=v->now.x+j*kM*std::cos(v->now.yaw)-3*kM*std::sin(v->now.yaw);
        const float z=v->now.z-j*kM*std::sin(v->now.yaw)-3*kM*std::cos(v->now.yaw);
        const int l=g.w.net->lies(x,z);
        if (l>=0 && (l&8)) out[n++]={Cone,x,z,0,-1};
    }
    for (const Case& c : g.cases) {
        if (!c.on) continue;
        for (int k = 0; k < c.up && k < c.posts && n + 1 < room; ++k) {
            out[n++] = {Cone, c.px[k], c.pz[k], share(c.deed, uint32_t(k)) * 6, 0};
            const int j = k + 1 < c.posts ? k + 1 : 0;
            if (j ? j >= c.up : c.up < c.posts) continue;
            const float dx = c.px[j] - c.px[k], dz = c.pz[j] - c.pz[k];
            out[n++] = {Tape, c.px[k], c.pz[k], std::atan2(dx, dz), std::hypot(dx, dz)};
        }
        const walkers::Walker *f, *b;
        if constexpr (!kShowsStretcher) if (n < room && pair_of(c, f, b)) out[n++] = {Stretcher, .5f * (f->now.x + b->now.x), .5f * (f->now.z + b->now.z), std::atan2(f->now.x - b->now.x, f->now.z - b->now.z), 1.95f * kM};
    }
    return n;
}
void lies(uint32_t citizen, uint32_t deed, float x, float z, float yaw, bool alive) {
    if (!g.on) return;
    begin(deed, alive ? uint8_t(minds::KnockedDown) : uint8_t(minds::Killed), x, z);
    Case* const c = case_near(x, z, 45);
    if (!c || (c->body && c->gone < 0)) return;             // one at a time
    c->body = true;
    c->who = citizen;
    c->alive = alive;
    c->bx = x; c->bz = z; c->byaw = yaw;
}
bool carried(uint32_t citizen, float& x, float& z, float& yaw, float& up, float& much) {
    for (const Case& c : g.cases) {
        const walkers::Walker *f, *b;
        if (!c.on || c.who != citizen || c.lifted < 0 || c.gone >= 0 || !pair_of(c, f, b)) continue;
        yaw = std::atan2(f->now.x - b->now.x, f->now.z - b->now.z);
        x = .5f * (f->now.x + b->now.x) + std::sin(yaw) * .9f * kM;          // whoever lies on his back has his hips .9 m behind his place
        z = .5f * (f->now.z + b->now.z) + std::cos(yaw) * .9f * kM;
        up = .74f * kM;
        const float t = (std::min)(1.f, float(g.now.seconds - c.lifted) / 1.8f);
        much = t * t * (3 - 2 * t);
        return true;
    }
    return false;
}
bool doors(int i, int& slot, uint8_t& bits) {
    if (i < 0 || i >= kCases * 2) return false;
    const Case& c = g.cases[i / 2];
    const int k = i % 2;
    if (!c.on || !car_of(c, k) || !c.came[k]) return false;
    slot = c.car[k];
    bits = 0;
    const double t = g.now.seconds - c.out[k];
    if (k) bits = c.gone < 0 ? 1 << 3 | 1 << 4 : 0;         // the ambulance's behind, until he is in
    else if (t < 3) bits = 1 << 1 | 1 << 2;
    return true;
}
bool attending(uint32_t citizen) {
    for (const Officer& o : g.crew) if (o.of >= 0 && o.doing == Tends && g.cases[o.of].who == citizen) return true;
    return false;
}
bool fetched(uint32_t citizen) { for (const Case& c : g.cases) if (c.on && c.who == citizen && c.gone >= 0) return true; return false; }
uint32_t tended(int i) { return i >= 0 && i < kCases && g.cases[i].on && g.cases[i].body && g.cases[i].gone < 0 ? g.cases[i].who : ~0u; }
State state() { return law.state; }
bool arrest(Arrest& out) {
    if (!g.on || law.state != Taken) return false;
    out = Arrest();
    if (law.officer >= 0) out.officer = g.crew[law.officer].who;
    out.wanted = minds::wanted(g.now.minute);
    minds::Deed d;
    out.dead = minds::deed_of(minds::wanted_for(g.now.minute), d) && d.kind == minds::Killed;
    return true;
}
void released(bool by_herself) {
    if (!g.on) return;
    if (law.state == Taken || by_herself) {
        minds::deed({minds::kLara, minds::kNobody, minds::Arrested, g.now.x, g.now.z, g.now.minute, 0});
        minds::settled(g.now.minute, by_herself ? .02f : .05f);
        bill = {};
    }
    calm_down(300);
}
void leapt() {
    if (!g.on) return;
    for (Officer& o : g.crew) if (o.who != ~0u) { if (o.role != Beat || o.sent) g.w.folk->take_in(o.who); o = Officer(); }
    for (Case& c : g.cases) {
        for (int k = 0; k < 2 && c.on; ++k) if (parked(c, k)) g.w.cars->hold(c.car[k], .1f);
        c = Case();
    }
    law = {};
    law.quiet_until = g.now.seconds + 20;
}
void lets_go() { if (g.on && law.state != Quiet) calm_down(300); }
void gives_up() { note(7); released(true); }
int fine(std::wstring& en, std::wstring& ko) {
    if (bill.pounds <= 0) return 0;
    const Two& t = kSaid[kFirst[bill.kind ? K_bill_car : K_bill_peace]];
    en = t.en; ko = t.ko;
    return bill.pounds;
}
void fine_paid() { if (bill.pounds > 0) minds::settled(g.now.minute, .03f); bill = {}; }
bool says(Said& out) { if (!saying) return false; saying = false; out = said_; return true; }
const wchar_t* night_words(int which, uint32_t seed, bool ko) {
    const Two& t = kSaid[pick(which == 0 ? K_night : which == 1 ? K_free : K_pistols, seed)];
    return ko ? t.ko : t.en;
}
std::wstring report(int day, int i, bool ko) {
    static const Key kLine[] = {Keys, K_paper_death, K_paper_hurt, K_paper_shot, K_paper_night, K_paper_chase, K_paper_fine, K_paper_desk, K_paper_drive, K_paper_theft};
    for (const Line& l : paper) if (l.day == day && l.what && l.what < sizeof kLine / sizeof *kLine && i-- == 0) {
        bool found = false;                                 // whom they had by the evening they look for no longer
        for (const Line& q : paper) found = found || (l.what == 1 && (q.what == 4 || q.what == 7) && q.day == day);
        const Two& t = kSaid[pick(found ? K_paper_found : kLine[l.what], uint32_t(day))];
        return ko ? t.ko : t.en;
    }
    return L"";
}
namespace { constexpr uint32_t kSaved = 0x31544157; }       // "WAT1"
void save(std::vector<uint8_t>& out) {
    const uint32_t head[2] = {kSaved, uint32_t(paper.size())};
    out.clear();
    const auto add = [&](const void* p, size_t n) { const uint8_t* const b = static_cast<const uint8_t*>(p); out.insert(out.end(), b, b + n); };
    add(head, sizeof head);
    add(&bill, sizeof bill);
    if (!paper.empty()) add(paper.data(), sizeof(Line) * paper.size());
}
bool load(const uint8_t* data, size_t size) {
    bill = {};
    paper.clear();
    uint32_t head[2];
    if (size < sizeof head + sizeof bill) return false;
    std::memcpy(head, data, sizeof head);
    if (head[0] != kSaved || head[1] > 64 || size != sizeof head + sizeof bill + sizeof(Line) * head[1]) return false;
    std::memcpy(&bill, data + sizeof head, sizeof bill);
    if (bill.pounds < 0 || bill.pounds > 500) bill = {};
    paper.resize(head[1]);
    if (head[1]) std::memcpy(paper.data(), data + sizeof head + sizeof bill, sizeof(Line) * head[1]);
    return true;
}
Stats stats() {
    Stats s = g.stats;
    s.cases = s.officers = 0;
    for (const Case& c : g.cases) s.cases += c.on;
    for (const Officer& o : g.crew) s.officers += o.who != ~0u;
    return s;
}
bool busy_with(uint32_t citizen) { for (const Officer& o : g.crew) if (o.who == citizen && citizen != ~0u) return true; return false; }
std::string tell() {
    static const char* const role[] = {"pc1", "pc2", "medic1", "medic2", "beat"};
    static const char* const doing[] = {"goes", "looks", "kneels", "pegs", "guards", "rings", "asks", "tends", "fetches", "lifts", "bears", "loads", "home", "follows", "speaks", "runs", "blown", "searches"};
    static const char* const st[] = {"quiet", "sought", "approached", "asked", "told", "chased", "taken"};
    char t[160];
    std::snprintf(t, sizeof t, "%s %.2f", st[law.state], double(law.sure));
    std::string s = t;
    for (const Case& c : g.cases) if (c.on) { std::snprintf(t, sizeof t, " [case %u called %d cars %d%d tape %d/%d asked %d%s%s]", c.deed, c.called >= 0, c.came[0], c.came[1], c.up, c.posts, c.asked, c.lifted >= 0 ? " lifted" : "", c.gone >= 0 ? " gone" : ""); s += t;
        for (int k = 0; k < 2; ++k) if (const traffic::Vehicle* const v = car_of(c, k)) { std::snprintf(t, sizeof t, " car%d %.0f m off at %.0f m/s doing %d why %d", k, double(metres(v->now.x, v->now.z, c.x, c.z)), double(v->speed / kM), v->doing, v->why); s += t; }
    }
    for (const Officer& o : g.crew) if (o.who != ~0u) {
        const walkers::Walker* const w = body(o.who);
        const bool goes = o.doing == Goes;
        std::snprintf(t, sizeof t, " %s:%s%s%s(%.0f)", role[o.role], doing[o.doing], goes ? ">" : "", goes ? doing[o.next] : "", w ? double(goes ? metres(w->now.x, w->now.z, o.x, o.z) : metres(w->now.x, w->now.z, g.now.x, g.now.z)) : -1.);
        s += t;
    }
    return s;
}
} }
