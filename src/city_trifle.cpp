// See city_trifle.h.
#include "city_trifle.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include "city_citizens.h"
#include "city_net.h"
#include "city_people.h"
#include "city_walkers.h"

namespace trmod { namespace trifle {
namespace {
constexpr float kM = 434;
struct Two { const wchar_t *en, *ko, *formal; };             // formal: the Korean of whoever speaks so; null, the same
#include "street_words.inl"
constexpr uint8_t act_or(int number, uint8_t instead) { return number < int(city::kActs) ? uint8_t(number) : instead; }
constexpr uint8_t kFright = act_or(143, city::ActAghast), kBusk = act_or(147, city::ActStand);
bool plays_here() { return kBusk != city::ActStand; }         // as soon as there is a guitar for him

enum Step : uint8_t { None, Falls, Waits, Helped, Alone, Lost, Carried, Turned };          // what has become of the thing
struct {
    World w;
    bool on = false;
    minds::Now now;
    Her her;
    uint32_t tick = 0;
    minds::World was;                                       // the hooks before mine
    // ---- a mishap
    Step step = None;
    uint8_t kind = 0;                                       // Bag or Purse
    uint32_t who = ~0u, helper = ~0u;
    float x = 0, z = 0, yaw = 0;
    double since = 0, next = 90;
    uint8_t wants = 0;                                      // for a test: this kind, + 1
    // ---- the umbrella
    uint32_t kind_one = ~0u;
    double held = 0, umbrella_next = 0;
    bool over_her = false;
    // ---- somebody with a guitar
    uint32_t busker = ~0u;
    float bx = 0, bz = 0, byaw = 0;
    double busked = 0;
    bool paid = false;
    // ---- what she is at just now
    double leapt[5] = {-99, -99, -99, -99, -99};               // the last five times she left the ground, and where
    float leapt_x[5] = {}, leapt_z[5] = {};
    int leaps = 0;
    float on_car = 0, over = 0, still = 0, in_front = 0, runs = 0;
    int queue = -1;                                         // the place whose queue she has joined at the end, as one does
    double joined = 0;
    double last[minds::DeedKinds] = {};
    uint32_t grumbled[48] = {}, glance = 0;
    int keepers = 0;
} g;
Said said_;
bool saying = false;
char text_[160];

float share(uint32_t a, uint32_t b) { return float(traffic::mix(a * 0x9e3779b1u ^ b * 0x85ebca6bu ^ 0x51ED270Bu) >> 8) * (1.f / 16777216.f); }
float metres(float x, float z, float a, float b) { return std::hypot(x - a, z - b) / kM; }
const walkers::Walker* body(uint32_t who) { const int s = who == ~0u ? -1 : g.w.folk->slot_of(who); return s >= 0 ? &(*g.w.folk)[s] : nullptr; }
void say(uint32_t who, Key key) {
    const int n = kFirst[key + 1] - kFirst[key], k = kFirst[key] + int(share(who ^ uint32_t(g.now.seconds), key) * float(n)) % n;
    said_ = {who, kSaid[k].en, kSaid[k].formal && (kUniform[key] || g.w.book->manner(who) == 1) ? kSaid[k].formal : kSaid[k].ko};
    saying = true;
}
// Once in so many seconds, or it would be no longer a deed but the weather.
bool did(uint8_t kind, uint32_t to, float x, float z, double every, uint8_t size = 0) {
    if (g.now.seconds < g.last[kind]) return false;
    g.last[kind] = g.now.seconds + every;
    minds::deed({minds::kLara, to, kind, x, z, g.now.minute, size});
    return true;
}
float to_her(const walkers::Walker& w) { return metres(w.now.x, w.now.z, g.her.x, g.her.z); }
bool can_be_asked(const walkers::Walker& w) {
    return (w.doing == walkers::Walk || w.doing == walkers::Stand) && w.with < 0 && w.act == minds::kActNone && !(g.was.on_duty && g.was.on_duty(w.id)) && !minds::gone(w.id);
}

// ---- standing on cars, driving on pavements, pushing in
void on_the_car() {
    g.on_car = g.her.on_car && !g.her.riding ? g.on_car + 1 / 30.f : 0;
    if (g.on_car < 1.1f || g.now.seconds < g.last[minds::OnTheCar]) return;
    // Whose is it? Somebody near by who has one and is on foot; more often he is in a shop and hears of it.
    uint32_t owner = ~0u;
    float least = 24;
    for (int i = 0; i < g.w.folk->size(); ++i) {
        const auto& w = (*g.w.folk)[i];
        if (w.doing == walkers::Away || g.w.book->age(w.id) < 20 || share(w.id, 71) > .3f) continue;
        if (const float d = to_her(w); d < least) { least = d; owner = w.id; }
    }
    did(minds::OnTheCar, owner == ~0u ? minds::kNobody : minds::as_who(owner), g.her.x, g.her.z, 45);
}
void over_the_pavement(float speed) {
    const int l = g.her.riding && speed > 4 ? g.w.net->lies(g.her.x, g.her.z) : -1;
    const bool road = l < 0 || l & (8 | 16);
    g.over = road ? (std::max)(0.f, g.over - 1 / 15.f) : g.over + 1 / 30.f;
    if (g.over < .7f) return;
    bool anybody = false;
    for (int i = 0; i < g.w.folk->size() && !anybody; ++i) { const auto& w = (*g.w.folk)[i]; anybody = w.doing != walkers::Away && to_her(w) < 22; }
    if (anybody && did(minds::OverPavement, minds::kNobody, g.her.x, g.her.z, 18, uint8_t((std::min)(70.f, 24 + 3 * speed)))) g.over = 0;
}
void at_the_queue(float speed) {
    if (g.her.riding || g.her.room >= 0) { g.in_front = 0; return; }
    // Who stands in line near her, and for what?
    int place = -1, many = 0, first = -1, last = -1;
    float front = 1e9f, back = -1;
    for (int i = 0; i < g.w.folk->size(); ++i) {
        const auto& w = (*g.w.folk)[i];
        if (w.doing != walkers::Queue || w.place < 0 || to_her(w) > 7) continue;
        if (place < 0) place = w.place;
        if (w.place != place) continue;
        ++many;
        const auto& p = g.w.net->places[size_t(place)];
        const float d = metres(w.now.x, w.now.z, p.x, p.z);
        if (d < front) { front = d; first = i; }
        if (d > back) { back = d; last = i; }
    }
    if (many < 2) { g.in_front = 0; if (place != g.queue) g.queue = -1; return; }
    const auto& p = g.w.net->places[size_t(place)];
    const float hers = metres(g.her.x, g.her.z, p.x, p.z), behind = to_her((*g.w.folk)[last]);
    if (behind < 1.9f && hers > back && speed < .6f) { if (g.queue != place) { g.queue = place; g.joined = g.now.seconds; } return; }        // at the end of it, as one does
    if (g.queue == place && g.now.seconds - g.joined > 3) return;                         // she has waited her turn
    // Along the line from the first to the last: before the first one, or in between.
    const auto &a = (*g.w.folk)[first].now, &z = (*g.w.folk)[last].now;
    const float dx = z.x - a.x, dz = z.z - a.z, l = (std::max)(std::hypot(dx, dz), 1.f), u = ((g.her.x - a.x) * dx + (g.her.z - a.z) * dz) / (l * kM), v = std::fabs((g.her.x - a.x) * dz - (g.her.z - a.z) * dx) / (l * kM);
    const bool before = speed < .5f && ((u < .35f && u > -1.5f && v < 1.1f) || (u >= .35f && u < l / kM - .25f && v < .55f));
    g.in_front = before ? g.in_front + 1 / 30.f : 0;
    if (g.in_front < 2.2f) return;
    int next = last;                                        // who stands behind her now
    float least = 1e9f;
    for (int i = 0; i < g.w.folk->size(); ++i) {
        const auto& w = (*g.w.folk)[i];
        if (w.doing != walkers::Queue || w.place != place) continue;
        const float at = ((w.now.x - a.x) * dx + (w.now.z - a.z) * dz) / (l * kM);
        if (at > u - .1f && at < least) { least = at; next = i; }
    }
    if (did(minds::PushedIn, minds::as_who((*g.w.folk)[next].id), g.her.x, g.her.z, 60)) g.in_front = 0;
}

// ---- a bag, a purse
void over(double pause) { g.step = None; g.who = g.helper = ~0u; g.next = g.now.seconds + pause; }
void enter(Step s) { g.step = s; g.since = g.now.seconds; }
void begin_mishap(float speed) {
    if (g.now.seconds < g.next || g.tick % 15 || g.her.riding || g.her.armed || g.her.room >= 0 || g.now.talking || speed > 3 || minds::wanted(g.now.minute) > .1f) return;
    int n = 0;
    minds::shunned(n);
    if (n) return;                                          // not beside something terrible
    int best = -1;
    float most = 0;
    const float sn = std::sin(g.her.yaw), cs = std::cos(g.her.yaw);
    for (int i = 0; i < g.w.folk->size(); ++i) {
        const auto& w = (*g.w.folk)[i];
        if (w.doing != walkers::Walk || !can_be_asked(w) || g.w.book->age(w.id) < 18) continue;
        const float dx = w.now.x - g.her.x, dz = w.now.z - g.her.z, d = std::hypot(dx, dz) / kM;
        if (d < 5 || d > 15 || (dx * sn + dz * cs) / kM < .5f * d || !g.w.net->sees(w.now.x, w.now.z, g.her.x, g.her.z)) continue;
        const int l = g.w.net->lies(w.now.x, w.now.z);
        if (l < 0 || l & (8 | 16)) continue;
        const float v = share(w.id, uint32_t(g.now.seconds)) + (w.extra & walkers::Bag ? .8f : 0.f) + (w.extra & walkers::Old_ ? .3f : 0.f);
        if (v > most) { most = v; best = i; }
    }
    if (best < 0) { g.next = g.now.seconds + 4; return; }
    const auto& w = (*g.w.folk)[best];
    g.who = w.id;
    g.kind = g.wants ? uint8_t(g.wants - 1) : share(w.id, uint32_t(g.now.seconds) + 7) < .6f ? Bag : Purse;
    g.wants = 0;
    g.x = w.now.x + std::sin(w.now.yaw + 1.4f) * .3f * kM; g.z = w.now.z + std::cos(w.now.yaw + 1.4f) * .3f * kM; g.yaw = w.now.yaw;
    enter(g.kind == Bag ? Falls : Lost);
}
uint32_t somebody_kind() {                                  // who goes and helps if Lara does not
    uint32_t best = ~0u;
    float least = 11;
    for (int i = 0; i < g.w.folk->size(); ++i) {
        const auto& w = (*g.w.folk)[i];
        if (w.id == g.who || !can_be_asked(w) || g.w.book->age(w.id) < 14 || g.w.book->courtesy(w.id) < 66 || share(w.id, 72) > .55f) continue;
        const float d = metres(w.now.x, w.now.z, g.x, g.z);
        if (d < least && g.w.net->sees(w.now.x, w.now.z, g.x, g.z)) { least = d; best = w.id; }
    }
    return best;
}
void mishap(float speed) {
    if (g.step == None) { begin_mishap(speed); return; }
    const double t = g.now.seconds - g.since;
    const walkers::Walker* const w = body(g.who);
    switch (g.step) {
    case Falls: if (!w) { over(60); return; } if (t > 1.6) { say(g.who, K_oh); enter(Waits); } return;
    case Waits:
        if (!w) { over(60); return; }
        if (g.helper == ~0u && t > 6 && (g.tick % 15) == 0 && metres(g.her.x, g.her.z, g.x, g.z) > 2.2f) g.helper = somebody_kind();
        if (g.helper != ~0u) {
            const walkers::Walker* const h = body(g.helper);
            if (!h) { g.helper = ~0u; return; }
            if (metres(h->now.x, h->now.z, g.x, g.z) < 1.3f) { minds::deed({minds::as_who(g.helper), minds::as_who(g.who), minds::Kindness, g.x, g.z, g.now.minute, 0}); enter(Helped); return; }
        }
        if (t > (g.helper == ~0u ? 14 : 24)) { g.helper = ~0u; enter(Alone); }
        return;
    case Helped: if (t > 3.4) over(200 + 260 * share(g.who, uint32_t(g.now.seconds))); return;
    case Alone: if (t > 3) over(200 + 260 * share(g.who, uint32_t(g.now.seconds))); return;
    case Lost:                                              // he walks on and knows nothing of it
        if (t > 75 || (t > 6 && metres(g.her.x, g.her.z, g.x, g.z) > 45)) over(120);          // somebody else has handed it in
        return;
    case Carried:                                           // she has it: he hears her steps behind him, and turns
        if (!w) { if (t > 240) over(60); return; }
        if (to_her(*w) < 4.2f) enter(Turned);
        else if (t > 400) over(60);
        return;
    case Turned:
        if (!w) { over(60); return; }
        if (to_her(*w) > 8) enter(Carried);
        return;
    default: return;
    }
}

// ---- in the rain
void umbrella(float speed) {
    if (g.kind_one != ~0u) {
        const walkers::Walker* const w = body(g.kind_one);
        const double t = g.now.seconds - g.held;
        if (!w || g.her.rain < .12f || g.her.riding || g.her.armed || g.her.roof || (!g.over_her && t > 16) || (g.over_her && (t > 55 || speed > 2.4f))) {
            if (w && g.over_her && t > 5) say(g.kind_one, K_dry_bye);
            g.kind_one = ~0u;
            g.umbrella_next = g.now.seconds + 260;
            return;
        }
        if (!g.over_her && to_her(*w) < 1.25f) {
            g.over_her = true;
            g.held = g.now.seconds;
            say(g.kind_one, K_dry);
            did(minds::UnderUmbrella, minds::as_who(g.kind_one), g.her.x, g.her.z, 120);
        }
        return;
    }
    g.still = g.her.rain > .3f && speed < .4f && !g.her.roof && !g.her.riding && !g.her.armed && g.her.room < 0 && !g.now.talking ? g.still + 1 / 30.f : 0;
    if (g.still < 7 || g.now.seconds < g.umbrella_next || g.tick % 15) return;
    float least = 14;
    for (int i = 0; i < g.w.folk->size(); ++i) {
        const auto& w = (*g.w.folk)[i];
        if (!(w.extra & walkers::Umbrella) || !can_be_asked(w) || g.w.book->age(w.id) < 25 || g.w.book->courtesy(w.id) < 60 || share(w.id, 73) > .5f) continue;
        const minds::Bond b = minds::bond(w.id);
        if (b.fear > 14 || b.liking < -8 || b.wariness > 55) continue;
        if (const float d = to_her(w); d < least && g.w.net->sees(w.now.x, w.now.z, g.her.x, g.her.z)) { least = d; g.kind_one = w.id; }
    }
    if (g.kind_one == ~0u) { g.umbrella_next = g.now.seconds + 5; return; }
    g.held = g.now.seconds;
    g.over_her = false;
}

// ---- hooks
bool duty(int slot, uint32_t c, minds::Move& m) {
    using namespace city;
    if (g.was.duty && g.was.duty(slot, c, m)) return true;
    const auto& w = (*g.w.folk)[slot];
    const double t = g.now.seconds - g.since;
    m = {ActStand, MannerPlain, minds::LookAhead, minds::kNoWhere, .3f, 0};
    m.up = true;
    const auto at_it = [&] { m.look = minds::LookAt; m.at = minds::kDutyAt | 0x1000; };
    if (g.step != None && c == g.who) switch (g.step) {
    case Falls: if (t < .5) { m.act = minds::kActNone; m.up = false; return true; } m.act = kFright; at_it(); return true;
    case Waits: m.act = uint8_t(t < 3 ? ActAghast : ActStand); at_it(); return true;
    case Helped: m.act = uint8_t(t < 1.2 ? ActReach : ActNod); if (g.helper != ~0u && g.w.folk->slot_of(g.helper) >= 0) { m.look = minds::LookAt; m.at = minds::kSlotAt | g.w.folk->slot_of(g.helper); } else m.look = minds::LookLara; return true;
    case Alone: m.act = ActStoop; at_it(); return true;
    case Turned: m.act = uint8_t(t < 1 ? ActLookRound : ActStand); m.look = minds::LookLara; return true;
    default: return false;
    }
    if (g.step == Waits && c == g.helper) { m.act = ActWalk; m.at = minds::kDutyAt | 0x1000; m.haste = 1; m.seconds = .6f; if (metres(w.now.x, w.now.z, g.x, g.z) > 9) { m.at |= minds::kOffAt; m.off = -4; } return true; }
    if (g.step == Helped && c == g.helper) { m.act = uint8_t(t < 1.6 ? ActStoop : ActHandOver); if (const int s = g.w.folk->slot_of(g.who); s >= 0 && t > 1.6) { m.look = minds::LookAt; m.at = minds::kSlotAt | s; } else at_it(); return true; }
    if (c == g.kind_one) {
        m.look = minds::LookLara;
        const float d = to_her(w);
        if (d < 1.15f) { m.act = ActStand; m.seconds = .25f; return true; }
        m.act = ActWalk;
        m.at = minds::kLaraAt;
        m.reach = 1.1f;                                     // she must be within 1.25 m for either to be under it
        m.pace = d < 3 && g.over_her ? 1.7f : 0.f;
        if (d > 9) { m.at |= minds::kOffAt; m.off = -4; }
        return true;
    }
    if (plays_here() && c == g.busker) { m.act = kBusk; m.look = minds::LookAhead; m.seconds = 2; return true; }
    return false;
}
bool on_duty(uint32_t c) {
    if (g.was.on_duty && g.was.on_duty(c)) return true;
    return (g.step != None && g.step != Lost && g.step != Carried && (c == g.who || c == g.helper)) || c == g.kind_one || c == g.busker;
}
bool point(int32_t n, float& x, float& z) {
    if (n != 0x1000) return g.was.point && g.was.point(n, x, z);
    x = g.x; z = g.z;
    return g.step != None;
}

// ---- somebody with a guitar: a citizen who plays, on a dry afternoon, at one of the corners where people have time
constexpr struct { float u, v; } kPitch[] = {{203.5f, 306.5f}, {212.f, 331.f}, {191.f, 300.f}, {335.f, 118.f}};
// She has no dance of her own. Five hops and somersaults on one spot in nine seconds are one, as far as anybody in the street can tell.
void hops_about() {
    if (!g.her.leaps || g.her.riding || g.her.room >= 0) return;
    const int i = g.leaps++ % 5;
    g.leapt[i] = g.now.seconds; g.leapt_x[i] = g.her.x; g.leapt_z[i] = g.her.z;
    for (int k = 0; k < 5; ++k) if (g.now.seconds - g.leapt[k] > 9 || std::hypot(g.leapt_x[k] - g.her.x, g.leapt_z[k] - g.her.z) > 3.5f * kM) return;
    did(minds::Dance, minds::kNobody, g.her.x, g.her.z, 60);
}
void music(float hour) {
    if (!plays_here() || g.tick % 90) return;
    const bool time_ = hour > 10.5f && hour < 16.8f && g.now.rain < .05f && g.now.dark < .4f;
    if (g.busker != ~0u) {
        const walkers::Walker* const w = body(g.busker);
        if (!w) { g.busker = ~0u; return; }
        if ((!time_ || minds::wanted(g.now.minute) > .3f) && to_her(*w) > 30) { g.w.folk->release(g.busker); g.busker = ~0u; }
        return;
    }
    if (!time_) return;
    const int day = int(g.now.minute / 1440);
    for (int k = 0; k < 4; ++k) {
        const float x = kPitch[k].u * 1024, z = kPitch[k].v * 1024, d = metres(x, z, g.her.x, g.her.z);
        if (share(uint32_t(day), uint32_t(k) + 91) > .55f || d > 130 || (d < 45 && g.w.net->sees(x, z, g.her.x, g.her.z))) continue;
        for (uint32_t i = 0; i < 400; ++i) {               // one of those who play; never a child, nobody who has to be somewhere
            const uint32_t c = traffic::mix(uint32_t(day) * 31 + uint32_t(k) * 7 + i * 101) % uint32_t(g.w.book->citizens());
            const char* const look = g.w.book->look(c, false);
            if (g.w.book->age(c) < 19 || g.w.book->age(c) > 60 || minds::gone(c) || body(c) || !*look || g.w.folk->works_at(c) >= 0) continue;
            if (g.w.folk->set_down(c, x, z, share(uint32_t(k), 5) * 6.28f) < 0) return;
            g.busker = c; g.bx = x; g.bz = z; g.paid = false;
            return;
        }
    }
}
}

void open(const World& w) {
    close();
    g.w = w;
    g.on = w.book && w.net && w.folk && w.book->ready();
}
void join(minds::World& w) {
    if (!g.on) return;
    g.was = w;
    w.duty = &duty;
    w.on_duty = &on_duty;
    w.point = &point;
}
void close() { g = {}; saying = false; }
void clatter(float x, float y, float z, bool hers) {
    if (!g.on || !minds::ready() || g.tick < g.glance || g.her.room >= 0) return;
    g.glance = g.tick + 22;                                 // one glance for the whole spill
    const auto sees = [&](const walkers::Walker& w, float reach) {
        if (std::fabs(w.now.y - y) > 850 || metres(w.now.x, w.now.z, x, z) > reach) return false;
        const float a[] = {w.now.x, w.now.y + 640, w.now.z}, b[] = {x, y + 55, z};
        return !g.was.wall || !g.was.wall(a, b);
    };
    for (int i = 0; i < g.w.folk->size(); ++i) {
        const auto& w = (*g.w.folk)[i];
        if (w.doing == walkers::Stand && sees(w, 5) && !(g.was.on_duty && g.was.on_duty(w.id)))
            g.w.folk->hold(w.id, x, z, .65f + .5f * share(w.id, g.tick));
    }
    if (!hers || !g.was.indoors || saying || g.keepers == 48) return;
    int count = 0;
    const auto* list = g.was.indoors(count);
    float best = 3.6f;
    uint32_t owner = ~0u;
    for (int i = 0; list && i < count; ++i) {
        const auto& s = list[i];
        if (s.room != -1 || s.within != walkers::AtCounter || s.w.id == ~0u || !sees(s.w, best)) continue;
        best = metres(s.w.now.x, s.w.now.z, x, z);
        owner = s.w.id;
    }
    if (owner == ~0u || g.w.book->age(owner) < 18 ||
        std::find(g.grumbled, g.grumbled + g.keepers, owner) != g.grumbled + g.keepers) return;
    g.grumbled[g.keepers++] = owner;
    said_ = {owner, L"Mind the stock. I've only just put it out.",
             L"\ubb3c\uac74 \uc880 \uc870\uc2ec\ud574 \uc918\uc694. \ubc29\uae08 \ub0b4\ub193\uc558\ub294\ub370."};
    saying = true;
}
void step(const Her& her, const minds::Now& n) {
    if (!g.on || !minds::ready()) return;
    g.her = her;
    g.now = n;
    ++g.tick;
    const float speed = std::hypot(her.vx, her.vz) / kM;
    on_the_car();
    over_the_pavement(speed);
    if (g.tick % 3 == 0) { at_the_queue(speed); g.in_front += g.in_front > 0 ? 2 / 30.f : 0; }
    mishap(speed);
    umbrella(speed);
    music(float(std::fmod(n.minute, 1440.) / 60));
    hops_about();
    g.runs = her.room >= 0 && her.guests > 1 && speed > 2.5f ? g.runs + 1 / 30.f : 0;
    if (g.runs > .8f) did(minds::RanInside, minds::kNobody, her.x, her.z, 60);
}
int items(Item* out, int room) {
    int n = 0;
    const auto put = [&](uint8_t kind, float x, float z, float yaw) { if (n < room) out[n++] = {kind, x, z, yaw}; };
    if (g.kind == Bag && (g.step == Falls || g.step == Waits || ((g.step == Helped || g.step == Alone) && g.now.seconds - g.since < 1.4))) {
        put(Bag, g.x, g.z, g.yaw);
        const float rolls = g.step == Falls ? float((std::min)(1., (g.now.seconds - g.since) / 1.3)) : 1.f;
        for (int k = 0; k < 4; ++k) { const float a = g.yaw + 1.2f * (share(g.who, uint32_t(k)) - .5f), r = (.35f + 1.1f * share(g.who, uint32_t(k) + 9)) * kM * rolls * (2 - rolls); put(Orange, g.x + std::sin(a) * r, g.z + std::cos(a) * r, a); }
    }
    if (g.step == Lost) put(Purse, g.x, g.z, g.yaw);
    if (g.busker != ~0u && body(g.busker)) put(Case, g.bx + std::sin(g.byaw) * .8f * kM, g.bz + std::cos(g.byaw) * .8f * kM, g.byaw);
    return n;
}
namespace {
enum What : uint8_t { Nothing, PicksUp, TakesPurse, GivesBack, GivesCoin };
What shown = Nothing;                                    // what she has been offered stays a little beyond its reach
What within(Offer& o) {
    if (g.her.riding || g.her.armed || g.her.room >= 0) return Nothing;
    What best = Nothing;
    o.off = 9;
    const auto weigh = [&](What w, float x, float z, float reach, Key key) {
        const float dx = x - g.her.x, dz = z - g.her.z, d = std::hypot(dx, dz) / kM;
        if (d > reach + (w == shown ? .35f : 0.f)) return;
        const float off = d < .5f ? 0.f : std::fabs(std::remainder(std::atan2(dx, dz) - g.her.yaw, 6.2831853f));
        if (off > (w == shown ? 1.4f : 1.1f) || off >= o.off) return;
        const Two& t = kSaid[kFirst[key]];
        o = {t.en, t.ko, off, d};
        best = w;
    };
    if (g.kind == Bag && (g.step == Falls || g.step == Waits) && g.now.seconds - g.since > (g.step == Falls ? 1. : 0.)) weigh(PicksUp, g.x, g.z, 1.7f, K_pick_up);
    if (g.step == Lost) weigh(TakesPurse, g.x, g.z, 1.6f, K_take_purse);
    if (g.step == Turned) if (const walkers::Walker* const w = body(g.who)) weigh(GivesBack, w->now.x, w->now.z, 2.3f, K_give_back);
    if (g.busker != ~0u && !g.paid) weigh(GivesCoin, g.bx + std::sin(g.byaw) * .8f * kM, g.bz + std::cos(g.byaw) * .8f * kM, 1.6f, K_give_coin);
    return best;
}
}
void leapt() { if (g.on && g.step != None) over(60); g.kind_one = ~0u; g.over_her = false; }
bool offers(Offer& out) { shown = g.on ? within(out) : Nothing; return shown != Nothing; }
bool takes() {
    Offer o;
    if (!g.on) return false;
    switch (within(o)) {
    case PicksUp:
        g.helper = ~0u;
        g.last[minds::PickedUp] = 0;
        did(minds::PickedUp, minds::as_who(g.who), g.x, g.z, 0);
        say(g.who, K_thanks_bag);
        enter(Helped);
        return true;
    case TakesPurse: enter(Carried); return true;
    case GivesBack:
        g.last[minds::Returned] = 0;
        did(minds::Returned, minds::as_who(g.who), g.her.x, g.her.z, 0);
        say(g.who, K_thanks_purse);
        g.helper = ~0u;
        enter(Helped);
        return true;
    case GivesCoin:
        if (g.w.pay && !g.w.pay(100)) return false;
        g.paid = true;
        g.last[minds::Coin] = 0;
        did(minds::Coin, minds::as_who(g.busker), g.her.x, g.her.z, 0);
        say(g.busker, K_thanks_coin);
        return true;
    default: return false;
    }
}
bool says(Said& out) { if (!saying) return false; saying = false; out = said_; return true; }
bool spills(uint32_t citizen) {
    const walkers::Walker* const w = g.on && g.step == None && !g.her.riding ? body(citizen) : nullptr;
    if (!w || !(w->extra & walkers::Bag) || g.w.book->age(citizen) < 18 || (g.was.on_duty && g.was.on_duty(citizen))) return false;
    g.who = citizen;
    g.kind = Bag;
    g.wants = 0;
    g.x = w->now.x + std::sin(w->now.yaw + 1.4f) * .3f * kM; g.z = w->now.z + std::cos(w->now.yaw + 1.4f) * .3f * kM; g.yaw = w->now.yaw;
    enter(Falls);
    return true;
}
void rehearse(uint8_t kind) { over(0); g.wants = uint8_t(kind + 1); }
uint32_t whose() { return g.step == None ? ~0u : g.who; }
const char* tell() {
    static const char* const step[] = {"nothing", "falls", "waits", "helped", "alone", "lost", "carried", "turned"};
    std::snprintf(text_, sizeof text_, "%s %s of %d, helper %d; umbrella %d%s; busker %d", step[g.step], g.kind == Bag ? "bag" : "purse", int(g.who), int(g.helper), int(g.kind_one), g.over_her ? " over her" : "", int(g.busker));
    return text_;
}
} }
