#include "life_clock.h"
#include "city_brawl_fit.h" // BRAWL
// The people of Kingsmere. See city_walkers.h; ways and places are made by laras_home/city/walks.py.
//
// Three layers: the diary (a pure function of who and which day), the route (shortest way over the network with a
// little
// taste of one's own), and the step (a point ahead on the route, the pavement's edges as walls, and everybody near him
// as somebody who also gives way: optimal reciprocal collision avoidance).
#include "city_walkers.h"
#include "wheels_bridge.inl" // JOY wheels
#include "toys.h" // JOY toys
#include "city_feel.h" // FEEL
#include "city_people.h"
#include "city_front.h"
#include "city_traffic.h"
#include <algorithm>
#include <cstdio>
#include <chrono>

namespace trmod { namespace walkers {
using namespace trmod::traffic;
using walkers::Doing;                   // traffic has a Doing of its own
namespace {
int64_t micros() {
    return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
constexpr float M = kMetre, kRadius = .24f * M, kCell = 2 * kBlock;
constexpr int kCells = 256;
#include "wheels_walk.inl" // JOY wheels
constexpr uint8_t kBears = 131;                             // city::ActBearFore, as soon as the people have it: whoever goes with him walks behind
constexpr float kNowhere = 1e9f;
enum Folk : uint8_t { Kid, Worker, Keeper, Retired, Visitor, Housekeeper };
constexpr uint32_t bit(int k) { return 1u << k; }
constexpr uint32_t kEat = bit(Cafe) | bit(Shop) | bit(Pub), kRest = bit(Bench) | bit(Grass) | bit(Quay),
                   kSights = bit(Monument) | bit(Church) | bit(Quay) | bit(Stall) | bit(Cafe) | bit(Shop);

uint32_t draw(uint32_t id, uint32_t what) { return mix(id * 0x9e3779b1u ^ what * 0x85ebca6bu ^ 0x5bd1e995u); }
float chance(uint32_t id, uint32_t what) { return float(draw(id, what) >> 8) * (1.f / 16777216.f); }
float span(uint32_t id, uint32_t what, float a, float b) { return a + (b - a) * chance(id, what); }

bool doorway(int kind) {
    return kind <= Hall;
}
bool lined(int kind) { return kind == BusStop || kind == Phone || kind == Post || kind == News; }
constexpr int kAround = 80;                         // people within fifteen metres of her: from here on nobody more sets out for the market (a market morning has 45 to 70 within 25 m)
constexpr int kSquare = 720;                        // and so many altogether at the stalls or on their way there, for where she comes to next
constexpr int kMilling = 100;                        // so many at most stand about or drift between the stalls, with all who are with them; where she is rather than beyond the next row
// walks.py gives each half of a stall two. On a market day they stand elbow to elbow in the aisle she is in; beyond the next row of stalls,
// where she sees heads, two will do: more than three hundred within fifteen metres are too many for a weaker card (review).
int holds(const Place& p, const Scene& w) {
    if ((p.kind == Grass && !w.picnic) || (p.kind == Bench && w.rain > .3f)) return 0;
    if (p.kind != Stall) return p.room;
    const float a = p.yaw * (2 * kPi / 65536);
    return fabsf((w.x - p.x) * sinf(a) + (w.z - p.z) * cosf(a)) < 4.6f * M ? 4 : 2;
}
Doing habit(int kind) {
    switch (kind) {
    case Bench: return Sit;
    case Grass: return Lie;
    case Quay: return Lean;
    case Stall: return Browse;
    case Monument: return Stand;
    case Phone: return Call;
    case BusStop: case Post: case News: return Queue;
    default: return Away;
    }
}

// ---- reciprocal avoidance (van den Berg and others 2011), in units and seconds
struct V { float x, z; };
V operator+(V a, V b) { return {a.x + b.x, a.z + b.z}; }
V operator-(V a, V b) { return {a.x - b.x, a.z - b.z}; }
V operator*(V a, float k) { return {a.x * k, a.z * k}; }
float dot(V a, V b) { return a.x * b.x + a.z * b.z; }
float det(V a, V b) { return a.x * b.z - a.z * b.x; }
struct Half { V p, d; };                                    // the free side is to the left of d

bool on_line(const Half* h, int n, float r, V want, bool dir, V& out) {
    const float a = dot(h[n].p, h[n].d), disc = a * a + r * r - dot(h[n].p, h[n].p);
    if (disc < 0) return false;
    const float q = sqrtf(disc);
    float lo = -a - q, hi = -a + q;
    for (int i = 0; i < n; ++i) {
        const float den = det(h[n].d, h[i].d), num = det(h[i].d, h[n].p - h[i].p);
        if (fabsf(den) < 1e-5f) { if (num < 0) return false; continue; }
        const float t = num / den;
        if (den >= 0) hi = (std::min)(hi, t); else lo = (std::max)(lo, t);
        if (lo > hi) return false;
    }
    const float t = dir ? (dot(want, h[n].d) > 0 ? hi : lo) : clampf(dot(h[n].d, want - h[n].p), lo, hi);
    out = h[n].p + h[n].d * t;
    return true;
}
int solve2(const Half* h, int n, float r, V want, bool dir, V& out) {
    if (dir) out = want * r;
    else if (dot(want, want) > r * r) out = want * (r / sqrtf(dot(want, want)));
    else out = want;
    for (int i = 0; i < n; ++i)
        if (det(h[i].d, h[i].p - out) > 0) {
            const V was = out;
            if (!on_line(h, i, r, want, dir, out)) { out = was; return i; }
        }
    return n;
}
// too crowded: hurt as little as possible
void solve3(const Half* h, int n, int walls, int from, float r, V& out) {
    float worst = 0;
    Half p[32];
    for (int i = from; i < n; ++i) {
        if (det(h[i].d, h[i].p - out) <= worst) continue;
        int m = 0;
        for (; m < walls; ++m) p[m] = h[m];
        for (int j = walls; j < i; ++j) {
            Half q;
            const float d = det(h[i].d, h[j].d);
            if (fabsf(d) < 1e-5f) {
                if (dot(h[i].d, h[j].d) > 0) continue;
                q.p = (h[i].p + h[j].p) * .5f;
            } else q.p = h[i].p + h[i].d * (det(h[j].d, h[i].p - h[j].p) / d);
            q.d = h[j].d - h[i].d;
            const float l = sqrtf(dot(q.d, q.d));
            if (l < 1e-5f) continue;
            q.d = q.d * (1 / l);
            p[m++] = q;
        }
        const V was = out;
        if (solve2(p, m, r, {-h[i].d.z, h[i].d.x}, true, out) < m) out = was;
        worst = det(h[i].d, h[i].p - out);
    }
}
}

// ------------------------------------------------------------------------------------------------ who they are
constexpr int kDay = 24;                                    // lines of a day
struct Person { uint8_t folk; bool commutes; int home, work; };

bool Walkers::start(Net& net, const Settings& s, const Book* book) {
    net_ = &net;
    set_ = s;
    book_ = book && book->citizens() > 0 ? book : nullptr;
    citizens_ = uint32_t((std::max)(1, (std::min)(book_ ? book_->citizens() : s.citizens, 60000)));
    set_.most = (std::max)(8, (std::min)(s.most, 4000));
    dice_.s = s.seed ^ 0x51ab;
    for (auto& v : by_kind_) v.clear();
    homes_.clear();
    float all = 0;
    for (uint32_t i = 0; i < net.places.n; ++i) {
        const Place& p = net.places[i];
        by_kind_[p.kind].push_back(uint16_t(i));
        if (p.kind == Home) { all += p.room; homes_.push_back({all, uint16_t(i)}); }
    }
    if (homes_.empty()) return false;
    by_market_.assign(net.places.n, uint8_t(0));
    for (uint16_t k : by_kind_[Stall])
        for (uint32_t i = 0; i < net.places.n; ++i)
            if (fabsf(net.places[i].x - net.places[k].x) < 30 * M && hypotf(net.places[i].x - net.places[k].x, net.places[i].z - net.places[k].z) < 30 * M) by_market_[i] = 1;
    slot_.assign(citizens_, -1);
    late_.assign(citizens_, 0.f);
    done_.assign(citizens_, 0xFFFF);
    kept_.assign(citizens_, uint8_t(0));
    crowd_.assign(net.ways.n, 0.f);
    barred_.assign(net.ways.n, uint8_t(0));
    barred_key_ = 0;
    nshun_ = 0;
    path_cost_.assign(net.nodes.n, 0.f);
    path_mark_.assign(net.nodes.n, 0u);
    path_from_.assign(net.nodes.n, -1);
    cell_.assign(size_t(kCells) * kCells, -1);
    vcell_.assign(size_t(kVCells) * kVCells, -1);
    vehs_.reserve(256);
    vnext_.reserve(256);
    vcell_used_.reserve(256);
    // Local errands use two real addresses on the pedestrian graph. Keep
    // the short list here, independent of the camera, time and weather.
    nearby_.clear();
    nearby_.resize(net.places.n);
    std::vector<std::vector<uint16_t>> bins; // JOY grid
    const int width=(std::max)(1,(net.blocks()+31)/32);
    bins.resize(width*width);
    for (uint32_t i = 0; i < net.places.n; ++i) {
        const Place& p = net.places[i];
        if (p.kind == Grass || p.kind == School || p.kind == Brink || p.kind == Church) continue;
        const int x = int(clampf(p.x / (32*kBlock), 0, float(width-1))), z = int(clampf(p.z / (32*kBlock), 0, float(width-1)));
        for (int a = (std::max)(0,x-1); a <= (std::min)(width-1,x+1); ++a)
            for (int b = (std::max)(0,z-1); b <= (std::min)(width-1,z+1); ++b)
                for (uint16_t j : bins[a*width+b]) {
                    const Place& q = net.places[j];
                    const float d = hypotf(q.x-p.x, q.z-p.z);
                    if (d < 7*M || d > 52*M) continue;
                    nearby_[i].push_back(j);
                    nearby_[j].push_back(uint16_t(i));
                }
        bins[x*width+z].push_back(uint16_t(i));
    }
    outings_.reserve(size_t(set_.most)*2);
    clear();
    return true;
}
void Walkers::clear() {
    men_.assign(size_t(set_.most), Man());
    out_.assign(size_t(set_.most), Walker{});
    next_.assign(size_t(set_.most), -1);
    spare_.clear();
    for (int i = set_.most - 1; i >= 0; --i) spare_.push_back(i);
    std::fill(slot_.begin(), slot_.end(), -1);
    taken_.assign(net_->places.n, uint8_t(0));
    side_.assign(net_->places.n, uint8_t(0));
    line_.assign(net_->places.n, {});
    std::fill(cell_.begin(), cell_.end(), -1);
    cell_used_.clear();
    std::fill(vcell_.begin(), vcell_.end(), int16_t(-1));
    vcell_used_.clear();
    vehs_.clear();
    vnext_.clear();
    sights_.clear();
    reach_ = set_.reach;
    tick_ = cursor_ = fill_ = 0;
    std::fill_n(footing, men_.size(), Footing{}); // JOY wheels
    visiting_.assign(net_->places.n, 0);
    opening_ = -1;
    outings_.clear();
    heap_.reserve(net_->ways.n * 2);
    cell_used_.reserve(men_.size());
    for (unsigned i = 0; i < net_->places.n; ++i)
        if (lined(net_->places[i].kind)) line_[i].reserve(net_->places[i].room);
    stats_ = Stats{};
    stats_.citizens = int(citizens_);
}

int Walkers::lead(uint32_t c) const {                       // couples, friends, a mother with her child
    const uint32_t r = c & 3;
    if (r == 1 && chance(c >> 2, 7) < .42f) return int(c - 1);
    if (r == 2 && chance(c >> 2, 7) < .13f) return int(c - 2);
    return int(c);
}
void Walkers::person(uint32_t c, Person& p) const {
    c = uint32_t(lead(c));
    const float t = chance(c, 1);
    p.folk = t < .10f   ? Kid
             : t < .50f ? Worker
             : t < .60f ? Keeper
             : t < .74f ? Retired
             : t < .84f ? Visitor
                        : Housekeeper;
    // she has the child by the hand
    if (p.folk == Kid && (c & 3) == 0 && chance(c >> 2, 7) < .42f) p.folk = Housekeeper;
    p.commutes = p.folk == Worker && chance(c, 2) < .34f || p.folk == Visitor && chance(c, 2) < .75f;
    const Net& n = *net_;
    if (p.commutes) {
        const float k = chance(c, 3);
        const auto& v = by_kind_[k < .35f && !by_kind_[Station].empty()   ? Station
                                 : k < .75f && !by_kind_[BusStop].empty() ? BusStop
                                                                          : Brink];
        p.home = v.empty() ? homes_[0].second : v[draw(c, 4) % v.size()];
    } else {
        const float k = chance(c, 5) * homes_.back().first;
        p.home = std::lower_bound(homes_.begin(), homes_.end(), k, [](const auto& a, float b) {
                     return a.first < b;
                 })->second;
    }
    const Place& h = n.places[p.home];
    p.work = p.folk == Kid ? pick(draw(c, 6), bit(School), h.x, h.z, kNowhere)
             : p.folk == Keeper
                 ? pick(draw(c, 6), bit(Shop) | bit(Pub) | bit(Cafe), h.x, h.z, 170 * kBlock)
                 : pick(draw(c, 6), bit(Office) | bit(Office) | (chance(c, 8) < .35f ? bit(Works) : 0) | bit(Hall), h.x,
                        h.z, 190 * kBlock);
}
// One place of these kinds, by lot but not at the other end of town. The same seed finds the same one.
int Walkers::pick(uint32_t seed, uint32_t kinds, float x, float z, float reach) const {
    size_t all = 0;
    for (int k = 0; k < PlaceKinds; ++k) if (kinds & bit(k)) all += by_kind_[k].size();
    if (!all) return homes_[0].second;
    int best = -1;
    float least = 1e30f;
    for (uint32_t i = 0; i < 4; ++i) {
        size_t r = mix(seed + i * 0x9e3779b9u) % all;
        int k = 0;
        for (;; ++k) {
            if (!(kinds & bit(k))) continue;
            if (r < by_kind_[k].size()) break;
            r -= by_kind_[k].size();
        }
        const int p = by_kind_[k][r];
        const float d = hypotf(net_->places[p].x - x, net_->places[p].z - z);
        const float cost = reach > 1e8f ? d : fabsf(d - reach * .3f);       // a walk, not a journey
        if (cost < least) { least = cost; best = p; }
    }
    return best;
}
float Walkers::pace(uint32_t c) const {
    if (book_) return M * book_->pace(c);
    Person p;
    person(c, p);
    return M * (p.folk == Retired   ? span(c, 11, .85f, 1.15f)
                : p.folk == Visitor ? span(c, 11, .95f, 1.25f)
                : p.folk == Kid     ? span(c, 11, 1.1f, 1.4f)
                                    : span(c, 11, 1.2f, 1.6f));
}
float Walkers::walk_hours(int from, int to, float v) const {
    const Place& a = net_->places[from];
    const Place& b = net_->places[to];
    return hypotf(a.x - b.x, a.z - b.z) * 1.35f / v / 3600.f * rate_;
}

// A day. Hours run from four in the morning; what comes after midnight has more than 24.
int Walkers::book_day(uint32_t c, Line* out, int room) const {
    const int n = book_->day(c, plan_, out, room);
    return will_.alter ? will_.alter(c, out, n, room) : n;
}
int Walkers::written(uint32_t c, Line* out, int room) const { return book_ ? book_day(c, out, room) : 0; }
float Walkers::arrives(uint32_t c, const Entry* e, int i) const { return i > 0 && net_ && c < citizens_ ? e[i].from + walk_hours(e[i - 1].place, e[i].place, pace(c)) : e[0].from; }
int Walkers::diary(uint32_t citizen, int day, Entry* e, int room) const {
    if (!net_ || citizen >= citizens_ || room < 2) return 0;
    if (book_) {                                             // somebody knows him better
        Line l[kDay];
        const int m = book_day(citizen, l, (std::min)(room, kDay));
        for (int i = 0; i < m; ++i) {
            const int at = l[i].place < net_->places.n ? l[i].place : 0, kind = net_->places[at].kind;
            e[i] = {l[i].from, i + 1 < m ? l[i + 1].from : 28.f, uint16_t(at), l[i].purpose, uint8_t(l[i].inside ? Away : habit(kind))};
        }
        return m;
    }
    const uint32_t c = uint32_t(lead(citizen)), s = draw(c, 100 + uint32_t(day));
    Person p;
    person(c, p);
    const float v = pace(c);
    int n = 0;
    float t = 4;
    const auto at = [&]() -> const Place& { return net_->places[e[n - 1].place]; };
    const auto put = [&](float from, int place, uint8_t why) {
        if (n >= room || place < 0) return;
        from = (std::max)(from, t);
        const int kind = net_->places[place].kind;
        const float way = n ? walk_hours(e[n - 1].place, place, v) : 0.f;
        // too late for that, or too far
        if (why != ToHome && from + way + walk_hours(place, p.home, v) > 28) return;
        if (n) e[n - 1].until = from;
        e[n++] = {from, (std::max)(28.f, from), uint16_t(place), why,
                  uint8_t(kind == BusStop && why == ToHome ? Queue : habit(kind))};
        t = from + way;                                      // he is there, not before
    };
    // to be there at
    const auto by = [&](float hour, int place, uint8_t why) {
        put(hour - walk_hours(e[n - 1].place, place, v), place, why);
    };
    const auto go = [&](uint32_t q, uint32_t kinds, float reach) {
        // The houses that have an inside are the ones people talk about: whoever wants such a place and has one in reach goes
        // there now and then.
        int near_[4], k = 0;
        for (int p : known_)
            if (k < 4 && (kinds & bit(net_->places[p].kind)) && hypotf(net_->places[p].x - at().x, net_->places[p].z - at().z) < reach) near_[k++] = p;
        if (k && chance(s, q + 700) < .24f) return near_[draw(s, q + 900) % uint32_t(k)];
        return pick(draw(s, q), kinds, at().x, at().z, reach);
    };
    put(4, p.home, AtHome);
    const bool weekend = day % 7 == 0 || day % 7 == 6;
    const bool sunday = day % 7 == 0;
    const float shift = span(s, 1, -.25f, .25f);
    int folk = p.folk;
    if (weekend && (folk == Worker || folk == Kid))
        folk = p.commutes ? -1 : folk == Kid ? int(Visitor) : int(Housekeeper);
    if (sunday && folk == Keeper) folk = Housekeeper;
    // Saturday is market day: some of those who are free go round the stalls first.
    if (day % 7 == 6 && (folk == Housekeeper || folk == Retired || folk == Visitor) && chance(s, 90) < .13f) {
        put(span(s, 91, 6.7f, 11.2f), go(92, bit(Stall), 260 * kBlock), ToMarket);
        for (uint32_t k = 0, more = 2 + draw(s, 93) % 4; k < more; ++k) {
            t += span(s, 94 + k, .08f, .32f);
            put(t, go(100 + k, bit(Stall), 18 * kBlock), ToMarket);
        }
        t += span(s, 106, .08f, .32f);
    }
    switch (folk) {
    case Kid:
        by(8.75f + shift * .5f, p.work, ToSchool);
        if (chance(s, 2) < .4f) {
            put(15.5f + shift, go(3, bit(Shop) | bit(Grass) | bit(Bench) | bit(Quay), 60 * kBlock), ToShop);
            t += span(s, 4, .2f, .6f);
        }
        put((std::max)(t, 15.5f + shift), p.home, ToHome);
        if (chance(s, 5) < .35f) {
            put(17 + shift, go(6, kRest | bit(Monument), 60 * kBlock), ToRest);
            t += span(s, 7, .5f, 1.4f);
            put(t, p.home, ToHome);
        }
        break;
    case Worker:
    case Keeper: {
        const float opens = folk == Keeper ? 8.6f : 7.6f + 1.6f * chance(c, 21);
        by(opens + shift, p.work, ToWork);
        if (chance(s, 2) < .72f) {                          // out for lunch
            const float noon = span(s, 3, 11.9f, 13.3f);
            put(noon, go(4, kEat | (chance(s, 5) < .5f ? kRest | bit(Stall) : 0u), 45 * kBlock), ToLunch);
            t += span(s, 6, .25f, .6f);
            if (chance(s, 7) < .4f) {
                put(t, go(8, kRest | bit(Stall) | bit(Post) | bit(Phone) | bit(News), 35 * kBlock), ToRest);
                t += span(s, 9, .15f, .4f);
            }
            put(t, p.work, ToWork);
        }
        const float ends = (folk == Keeper ? 17.7f : 16.6f + 1.6f * chance(c, 22)) + shift;
        t = (std::max)(t, ends);
        if (chance(s, 10) < .38f) {
            put(t, go(11, bit(Pub) | (ends < 17.6f ? bit(Shop) : 0u), 60 * kBlock), ends < 17.6f ? ToShop : ToPub);
            t += span(s, 12, .4f, 1.6f);
        }
        put(t, p.home, ToHome);
        if (!p.commutes && chance(s, 13) < .4f && t < 21) {
            put((std::max)(t + .7f, span(s, 14, 19, 20.8f)), go(15, bit(Pub) | bit(Cafe), 80 * kBlock), ToPub);
            t = (std::max)(t + .8f, span(s, 16, 21.5f, 23.2f));
            put(t, p.home, ToHome);
        }
        break;
    }
    case Retired:
        put(span(s, 2, 8.8f, 11),
            go(3, sunday ? bit(Church) : bit(Shop) | bit(Stall) | bit(Post) | bit(Cafe), 90 * kBlock), ToShop);
        t += span(s, 4, .3f, .9f);
        put(t, go(5, kRest | bit(Stall), 50 * kBlock), ToRest);
        t += span(s, 6, .4f, 1.3f);
        put(t, p.home, ToHome);
        if (chance(s, 7) < .6f) {
            put((std::max)(t + .6f, span(s, 8, 14, 16)), go(9, kRest | bit(Cafe) | bit(Monument), 90 * kBlock), ToRest);
            t += span(s, 10, .5f, 1.4f);
            put(t, p.home, ToHome);
        }
        break;
    case Visitor: {
        put(span(s, 2, 9, 11), go(3, kSights, 140 * kBlock), ToSee);
        const float until = span(s, 4, 15.5f, 19);
        for (uint32_t k = 0; k < 7 && t < until && n < room - 3; ++k) {
            t += span(s, 20 + k, .15f, .7f);
            put(t, go(30 + k, k == 3 ? kEat : kSights | kRest, 70 * kBlock), k == 3 ? ToLunch : ToSee);
        }
        t += span(s, 5, .3f, .8f);
        put(t, p.home, ToHome);
        break;
    }
    case Housekeeper: {
        put(span(s, 2, 9, 11.3f), go(3, bit(Shop) | bit(Stall), 80 * kBlock), chance(s, 4) < .3f ? ToMarket : ToShop);
        for (uint32_t k = 0; k < 3 && chance(s, 40 + k) < .62f; ++k) {
            t += span(s, 50 + k, .15f, .6f);
            put(t,
                go(60 + k, bit(Shop) | bit(Stall) | bit(Cafe) | bit(Post) | bit(Phone) | bit(News) | bit(Bench),
                   40 * kBlock),
                ToShop);
        }
        t += span(s, 5, .2f, .6f);
        put(t, p.home, ToHome);
        if (chance(s, 6) < .62f) {
            put((std::max)(t + .8f, span(s, 7, 14, 16.5f)), go(8, bit(Shop) | kRest | bit(Stall), 70 * kBlock), ToShop);
            t += span(s, 9, .3f, 1.f);
            put(t, p.home, ToHome);
        }
        if (weekend && chance(s, 10) < .45f) {
            put((std::max)(t + 1, span(s, 11, 19, 20.5f)), go(12, bit(Pub), 80 * kBlock), ToPub);
            t = (std::max)(t + .8f, span(s, 13, 22, 23.4f));
            put(t, p.home, ToHome);
        }
        break;
    }
    default: break;                                          // a commuter's day off is spent elsewhere
    }
    return n;
}
int Walkers::now_line(const Entry* e, int n, float hour) const {
    if (hour < 4) hour += 24;
    int k = 0;
    while (k + 1 < n && e[k + 1].from <= hour) ++k;
    return k;
}
int Walkers::slot_of(uint32_t citizen) const { return citizen < slot_.size() ? slot_[citizen] : -1; }

// ------------------------------------------------------------------------------------------------ the way there
bool Walkers::route(Man& m, int to) {
    const Place& p = net_->places[to];
    return route(m, p.way, p.s, p.x, p.z);
}
bool Walkers::route(Man& m, uint32_t way, float at_s, float to_x, float to_z) {
    const Net& n = *net_;
    const struct { uint32_t way; float s, x, z; } p = {way, at_s, to_x, to_z};
    const Way& a = n.ways[m.way];
    const Way& b = n.ways[p.way];
    m.nleg = m.leg = 0;
    m.last = false;
    ++routes_;
    if (m.way == p.way) { m.back = p.s < m.s; m.last = true; return true; }
    ++mark_;
    heap_.clear();
    const auto more = [](const auto& x, const auto& y) { return x.first > y.first; };
    const auto far_ = [&](uint32_t k) { return hypotf(n.nodes[k].x - p.x, n.nodes[k].z - p.z); };
    const auto push = [&](uint32_t k, float cost, int32_t from) {
        if (path_mark_[k] == mark_ && path_cost_[k] <= cost) return;
        path_mark_[k] = mark_;
        path_cost_[k] = cost;
        path_from_[k] = from;
        heap_.push_back({cost + far_(k), uint16_t(k)});
        std::push_heap(heap_.begin(), heap_.end(), more);
    };
    const float delay = m.push > 0 && !m.crossing ? 55 * M : 0.f;
    push(a.a, m.s + (m.back ? delay : 0.f), -1);
    push(a.b, a.length - m.s + (m.back ? 0.f : delay), -1);
    float best = kNowhere;
    int end = -1;
    unsigned visits = 0;
    while (!heap_.empty()) {
        if (deadline_ && (++visits & 63) == 0 && micros() >= deadline_) return false;
        std::pop_heap(heap_.begin(), heap_.end(), more);
        const auto t = heap_.back();
        heap_.pop_back();
        if (t.first >= best) break;
        const uint32_t k = t.second;
        const float cost = path_cost_[k];
        if (t.first > cost + far_(k) + 1) continue;
        if (k == b.a && cost + p.s < best) { best = cost + p.s; end = int(k); }
        if (k == b.b && cost + b.length - p.s < best) { best = cost + b.length - p.s; end = int(k); }
        const Node& q = n.nodes[k];
        for (int i = 0; i < q.count; ++i) {
            const uint16_t w = n.node_ways[q.first + i];
            const Way& e = n.ways[w];
            // everybody has his own way to work
            float d = e.length * (1 + .22f * float(mix(w * 7919u ^ m.id) & 255) / 255.f);
            d *= 1 + 2.5f * (std::max)(0.f, crowd_[w] - .35f);
            if (w == m.way) d += delay;
            if (!m.near_ && barred_[w] & (m.shy > 0 ? 3 : 1)) d += 300 * M;                    // past what lies there only if there is no other way
            // past other people's front doors only if he lives there
            if (e.kind == Doorway && w != p.way) d += 40 * M;
            if (e.kind == Over && e.crossing >= 0 && m.near_ && m.brisk > 0) d += 4.f * M;               // on duty: straight over
            else if (e.kind == Over && e.crossing >= 0)
                d += n.crossings[e.crossing].kind == Gap ? (e.length > 8.5f * kBlock   ? 130.f
                                                            : e.length > 6.5f * kBlock ? 70.f
                                                                                       : 14.f) *
                                                               M
                                                         : 6.f * M;
            push(e.a == k ? e.b : e.a, cost + d, int32_t(w));
        }
    }
    if (end < 0) return false;
    uint16_t back_[256];
    int len = 0;
    uint32_t k = uint32_t(end);
    while (path_from_[k] >= 0 && len < 255) {
        const uint16_t w = uint16_t(path_from_[k]);
        const bool against = n.ways[w].a == k;               // walked from b to a
        back_[len++] = uint16_t(w | (against ? 0x8000 : 0));
        k = against ? n.ways[w].b : n.ways[w].a;
    }
    m.back = k == a.a && !(a.a == a.b && m.s > a.length * .5f);
    const int keep = (std::min)(len, 63);
    for (int i = 0; i < keep; ++i) m.route[i] = back_[len - 1 - i];
    m.nleg = uint8_t(keep);
    if (keep == len) m.route[m.nleg++] = uint16_t(p.way | (uint32_t(end) == b.b ? 0x8000 : 0));
    return true;
}
void Walkers::set_out(Man& m, int me, int place) {
    leave_place(m, me);
    m.place = int16_t(place);
    m.doing = Walk;
    m.crossing = net_->ways[m.way].kind == Over;
    m.wait = m.stuck = 0;
    if (!route(m, place)) { m.nleg = 0; m.last = true; }                // never on a whole net
}
void Walkers::leave_place(Man& m, int me) {
    if (m.seated && m.place >= 0) {
        auto& q = line_[m.place];
        const auto it = std::find(q.begin(), q.end(), int16_t(me));
        if (it != q.end()) q.erase(it);
        else if (taken_[m.place]) {
            --taken_[m.place];
            side_[m.place] &= uint8_t(~(1u << (m.rank & 7)));
        }
    }
    m.seated = false;
}
void Walkers::remove(int me) {
    Man& m = men_[me];
    leave_place(m, me);
    if (m.visit >= 0) --visiting_[m.visit];
    if (m.id < slot_.size() && slot_[m.id] == me) slot_[m.id] = -1;
    Line l[kDay];
    const int written_ = written(m.id, l, kDay);
    for (int k = 0; k < 4; ++k) {                           // those he goes about with walk on by themselves
        const uint32_t c = !book_ ? k < 2 ? m.id + 1 + k : ~0u : m.line < written_ && k < l[m.line].many ? l[m.line].with[k] : ~0u;
        if (c < citizens_ && slot_[c] >= 0 && men_[slot_[c]].with == me) {
            Man& o = men_[slot_[c]];
            o.place = o.aim = m.place;                       // to the same door
            o.there = m.there;
            o.purpose = m.purpose;
            o.with = -1;
            o.nleg = o.leg = 0;
            o.last = false;
        }
    }
    m = Man();
    out_[me].doing = Away;
    out_[me].hid = false;
    spare_.insert(spare_.begin(), me);                      // the oldest free slot is used first
}

bool Walkers::hidden(const Scene& w, float x, float z, float near_) const {
    if (!w.watched) return true;
    const float dx = x - w.ex, dz = z - w.ez, d = hypotf(dx, dz);
    if (d > w.far_) return true;
    if (d < near_) return false;
    if (dx * w.lx + dz * w.lz < w.cone * d) return true;
    return !net_->sees(w.ex, w.ez, x, z);
}

// Is this citizen out of doors now, and near? Then here he is.
bool Walkers::wake(const Scene& w, uint32_t c, bool anywhere, int outing) {
    if (spare_.empty() || slot_[c] >= 0 || kept_[c] || (!book_ && uint32_t(lead(c)) != c)) return false;
    const Net& n = *net_;
    Entry e[kDay];
    const bool local = outing >= 0;
    const int count = local ? 2 : diary(c, w.day, e, kDay);
    if (local) {
        const auto& trip = outings_[outing];
        e[0] = {4, 5, trip.from, ToSee, Away};
        e[1] = {5, 24, trip.to, trip.purpose, Stand};
    }
    const float hour = w.hour < 4 ? w.hour + 24 : w.hour;
    int k = now_line(e, count, hour);
    if (k == 0) return false;
    if (!local && late_[c] > 0) {
        // Behind his own plan: still at what he set out for.
        while (k > 0 && hour - late_[c] < e[k].from) --k;
        if (k == 0) { late_[c] = 0; return false; }
    }
    const Entry& now = e[k];
    Line line[kDay];
    if (!local && book_ && written(c, line, kDay) > k && line[k].lead >= 0) {
        // With somebody: who comes out with him, if he is not out already.
        const uint32_t l = uint32_t(line[k].lead);
        if (l < citizens_ && slot_[l] < 0 && done_[l] != done_[c]) return false;
    }
    const Place& to = n.places[now.place];
    const Place& from = n.places[e[k - 1].place];
    if (now.purpose == ToStation && (now.doing == Away || (to.kind == BusStop && from.kind == BusStop))) return false;      // he is on the bus, or in somebody's car
    if (to.kind == Stall && (around_ >= kAround || square_ >= kSquare)) return false;     // the square is full where she is: he comes when somebody has gone
    if (to.kind == Stall && w.market_ready) {
        bool open_here = false;
        for (int i = 0; i < w.nboxes; ++i)
            if (w.boxes[i].stall && hypotf(w.boxes[i].x - to.x, w.boxes[i].z - to.z) < 3.8f * M) { open_here = true; break; }
        if (!open_here) return false;
    }
    const float v = pace(c), need = walk_hours(e[k - 1].place, now.place, v), gone = hour - late_[c] - now.from;
    const bool leaving = local && !anywhere && doorway(from.kind);
    const float progress = need > 1e-4f && done_[c] != uint16_t(w.day * 32 + k) ? gone / need : 2.f;
    const float f = local ? (leaving ? 0.f : span(c, 309, .04f, .94f)) : progress;
    ++stats_.abroad;
    const bool must = int64_t(c) == followed_;
    const float reach = must ? kNowhere : reach_;
    if (f >= 1) {
        // the bus has long come
        if (now.doing == Away || to.kind == BusStop && gone - need > .5f) { --stats_.abroad; return false; }
        if (nshun_ && shut(now.place, 0)) return false;     // nobody is found standing beside it
        const float d = hypotf(to.x - w.x, to.z - w.z);
        if (d > reach || !anywhere && !must && !hidden(w, to.x, to.z, 30 * M)) return false;
        if (lined(to.kind) ? line_[now.place].size() >= to.room : taken_[now.place] >= holds(to, w) && (to.kind != Stall || milling_ >= kMilling)) return false;
    } else {
        const float x = from.x + (to.x - from.x) * f, z = from.z + (to.z - from.z) * f;
        if (hypotf(x - w.x, z - w.z) > reach + 24 * kBlock) return false;
        if (routes_ >= 6 && !anywhere) { if (!local) cursor_ = c; return false; }       // enough for one step
    }
    uint32_t group[5] = {c};
    int needs = 1;
    if (book_ && !local) {
        for (int i = 0; i < line[k].many; ++i)
            if (line[k].with[i] < citizens_ && slot_[line[k].with[i]] < 0 && !kept_[line[k].with[i]]) group[needs++] = line[k].with[i];
    } else if (!book_)
        for (uint32_t i = 1; i < 3 && c + i < citizens_ && uint32_t(lead(c + i)) == c; ++i) group[needs++] = c + i;
    if ((to.kind == Stall && (around_ + needs > kAround || square_ + needs > kSquare)) || int(spare_.size()) < needs) return false;
    Man m;
    m.id = c;
    m.pace = v;
    m.lane = span(c, 12, -1.f, 1.f);
    Person who;
    person(c, who);
    if (book_) m.extra = uint8_t(book_->extra(c) | (now.purpose == ToSchool ? Uniform : 0));
    else m.extra =
        uint8_t((who.folk == Retired ? Old_ : 0) | (who.folk == Kid ? Child : 0) | (who.folk == Visitor ? Tourist : 0) |
                (chance(c, 13) < .33f ? Bag : 0) | (who.folk == Kid && chance(c, 14) < .7f ? Uniform : 0));
    m.purpose = now.purpose;
    m.there = now.doing;
    m.line = uint16_t(k);
    m.place = m.aim = int16_t(now.place);
    m.way = from.way;
    m.s = from.s;
    m.x = from.x;
    m.z = from.z;
    m.d = from.d;
    m.doing = Walk;
    if (f >= 1) {
        m.way = to.way;
        m.s = to.s;
        m.x = to.x;
        m.z = to.z;
        m.last = true;
    } else {
        if (!route(m, now.place)) return false;
        // Along it as far as he has come.
        float all = m.last ? fabsf(to.s - m.s) : (m.back ? m.s : n.ways[m.way].length - m.s);
        for (int i = 0; i + 1 < m.nleg; ++i) all += n.ways[m.route[i] & 0x7FFF].length;
        if (m.nleg) all += m.route[m.nleg - 1] & 0x8000 ? n.ways[to.way].length - to.s : to.s;
        const float along = clampf(f, 0.f, 1.f) * all, seconds = along / v;
        float left = along;
        const bool door = leaving || (!local && seconds < 7 && doorway(from.kind));
        if (seconds > 7 || !door) {
            float rest = m.last ? fabsf(to.s - m.s) : (m.back ? m.s : n.ways[m.way].length - m.s);
            while (left > rest && m.leg < m.nleg) {
                left -= rest;
                const uint16_t q = m.route[m.leg++];
                m.way = q & 0x7FFF;
                m.back = (q & 0x8000) != 0;
                m.s = m.back ? n.ways[m.way].length : 0.f;
                rest = n.ways[m.way].length;
            }
            m.s = clampf(m.s + (m.back ? -left : left), 0.f, n.ways[m.way].length);
            m.last = m.leg >= m.nleg && m.way == to.way;
            const bool on = n.ways[m.way].kind == Over;
            // too long to remember: the rest of it
            if (m.leg >= m.nleg && !m.last && (on || !route(m, now.place))) return false;
            float l, r;
            if (n.ways[m.way].kind == Over) m.crossing = true;
            Spot q = n.walk(m.way, m.s, 0, l, r);
            m.d = (m.back ? -m.lane : m.lane) > 0 ? fabsf(m.lane) * .7f * l : -fabsf(m.lane) * .7f * r;
            q = n.walk(m.way, m.s, m.d, l, r);
            m.x = q.x;
            m.z = q.z;
        }
        const float d = hypotf(m.x - w.x, m.z - w.z);
        if (d > reach) return false;
        for (int i = 0; i < nshun_; ++i) if (hypotf(m.x - shun_[i].x, m.z - shun_[i].z) < shun_[i].r) return false;
        // Out of his door before everybody's eyes, or out of the bus; otherwise only where nobody looks.
        const bool bus = from.kind == BusStop && from.link >= 0 && n.halt[from.link].bus >= 0 && seconds < 40;
        if (!anywhere && !must && !door && !bus && !hidden(w, m.x, m.z, 30 * M)) return false;
    }
    float l, r;
    const Spot q = n.walk(m.way, m.s, m.d, l, r);
    m.left = l;
    m.right = r;
    m.yaw = q.yaw + (m.back ? kPi : 0.f);
    if (!placing_) grid();
    int first = -1;
    int places[5] = {-1, -1, -1, -1, -1};
    for (int i = 0; i < needs; ++i) {
        const uint32_t who_ = group[i];
        if (slot_[who_] >= 0) continue;                      // walks by herself already
        const int me = spare_.back();
        places[i] = me;
        spare_.pop_back();
        Man& t = men_[me];
        t = m;
        t.id = who_;
        if (i) t.pace = pace(who_);
        if (i && book_) t.extra = uint8_t(book_->extra(who_) | (now.purpose == ToSchool ? Uniform : 0));
        t.ox = t.x;
        t.oz = t.z;
        t.oyaw = t.yaw;
        t.phase = chance(t.id, 15);
        slot_[t.id] = me;
        if (i == 0) first = me;
        else {
            t.with = int16_t(first);
            t.party = i == 1 ? .85f : i == 2 ? -.85f : i == 3 ? 1.7f : -1.7f;
            t.lane = span(t.id, 12, -1.f, 1.f);
            if (!book_ && chance(c >> 2, 9) < .3f) t.extra |= Child;
            t.x -= cosf(t.yaw) * t.party * .3f * kBlock;
            t.z += sinf(t.yaw) * t.party * .3f * kBlock;
            t.ox = t.x;
            t.oz = t.z;
        }
        Walker& o = out_[me];
        o = Walker{};
        o.id = t.id;
        o.look = draw(t.id, 0x10);
        o.was = o.now = {t.x, n.height(t.x, t.z), t.z, t.yaw};
        o.doing = Walk;
    }
    if (f >= 1) arrive(men_[first], first, w);
    // People already there start in their own seats or queue positions. Put
    // the rest of the party on free ground round them, never in their laps.
    for (int i = 0; i < needs; ++i) {
        const int me = places[i];
        if (me < 0) continue;
        Man& t = men_[me];
        if (t.doing == Away || t.id != group[i]) continue;
        if (t.seated) spot(t.place, lined(to.kind) ? int(line_[t.place].size()) - 1 : t.rank, t.x, t.z, t.yaw);
        const float x = t.x, z = t.z;
        bool placed = false;
        // A bench cannot move to make room for a party.
        const int tries = t.doing == Sit || t.doing == Lie ? 1 : 24;
        for (int j = 0; j < tries; ++j) {
            if (j) {
                const float a = t.yaw + j * 2.4f, d = (.53f + .094f * j) * M;
                t.x = x + sinf(a) * d; t.z = z + cosf(a) * d;
                const int s = n.lies(t.x, t.z);
                if ((s & 16) || ((s & 8) && !(n.lies(x, z) & 8))) { t.x = x; t.z = z; continue; }
            }
            if (w.person && hypotf(t.x-w.px, t.z-w.pz) < w.phalf + kRadius) continue;
            if (minds_her(w) && !view_.running()) { // JOY q_folk
                const crowd::V2 p{(t.x-w.px)/M,(t.z-w.pz)/M};
                if (crowd::dot(p,p)<1.28f*1.28f || view_.lens(p)) continue;
            }
            if (!clear_of_vehs(t.x, n.height(t.x, t.z), t.z, .22f * M)) continue;
            if (vacant(t, first, places, i) && (!w.free || w.free(t.x, n.height(t.x, t.z), t.z))) {
                placed = true;
                break;
            }
            t.x = x; t.z = z;
        }
        // A whole school can leave through one door. Where even the last
        // patch outside is taken, the next family comes out a little later.
        if (!placed && !must) {
            for (int j = needs - 1; j >= 0; --j) if (places[j] >= 0) remove(places[j]);
            return false;
        }
        t.ox = t.x; t.oz = t.z; t.oyaw = t.yaw;
        out_[me].was = out_[me].now = {t.x, n.height(t.x, t.z), t.z, t.yaw};
    }
    for (int i = 0; i < needs; ++i) {
        const int me = places[i];
        if (me < 0 || men_[me].doing == Away) continue;
        if (placing_) add_to_grid(me);
        if (hypotf(men_[me].x - w.x, men_[me].z - w.z) < 15 * M) ++around_;
        if (to.kind == Stall) ++square_;
    }
    if (local && first >= 0) {
        men_[first].visit = int16_t(now.place);
        ++visiting_[now.place];
        out_[first].visit = outings_[outing].trade;
        out_[first].work_clothes = out_[first].visit == 2 ? 2 : now.purpose == ToWork && to.kind == Office ? 1 : 0;
        if (out_[first].visit == 2) men_[first].extra &= ~Bag;
    }
    return true;
}

int Walkers::places() const { return net_ ? int(net_->places.n) : 0; }
int Walkers::party(uint32_t c) const {
    if (c >= citizens_) return 0;
    if (book_) return 1;
    if (uint32_t(lead(c)) != c) return 0;
    return uint32_t(lead(c + 1)) == c && c + 1 < citizens_ ? uint32_t(lead(c + 2)) == c && c + 2 < citizens_ ? 3 : 2 : 1;
}
bool Walkers::let_out(uint32_t c, const Scene& w) {
    if (c >= citizens_) return false;
    kept_[c] = 0;
    Entry e[kDay];
    const int n = diary(c, w.day, e, kDay);
    const float hour = w.hour < 4 ? w.hour + 24 : w.hour;
    const int k = now_line(e, n, hour);
    if (k == 0) return false;
    late_[c] = clampf(hour - e[k].from, 0.f, 3.f);              // however long he took over his glass, he leaves now
    return wake(w, c, true);
}
Walker Walkers::guise(uint32_t c, uint8_t purpose) const {
    Walker o{};
    o.id = c;
    o.look = draw(c, 0x10);
    o.purpose = purpose;
    o.with = -1;
    if (book_) { o.extra = book_->extra(c); return o; }
    Person who;
    person(c, who);
    const uint32_t first = uint32_t(lead(c));
    o.extra = uint8_t((who.folk == Retired ? Old_ : 0) | (who.folk == Kid ? Child : 0) | (who.folk == Visitor ? Tourist : 0) |
                      (c != first && chance(first >> 2, 9) < .3f ? Child : 0));
    return o;
}
int Walkers::lives_at(uint32_t c) const {
    if (c >= citizens_) return -1;
    if (book_) return book_->home(c);
    Person p;
    person(c, p);
    return p.home;
}
int Walkers::works_at(uint32_t c) const {
    if (c >= citizens_) return -1;
    if (book_) {
        Line l[kDay];
        const int n = written(c, l, kDay);
        for (int i = 0; i < n; ++i) if (l[i].purpose == ToWork) return l[i].place;
        return -1;
    }
    Person p;
    person(c, p);
    return p.folk == Worker || p.folk == Keeper ? p.work : -1;
}

// ------------------------------------------------------------------------------------------------ at the place
void Walkers::queue_spot(int place, int rank, float& x, float& z, float& yaw, float rain, float* out_s) const {
    const Place& p = net_->places[place];
    yaw = p.yaw * (2 * kPi / 65536);
    const float fx = sinf(yaw), fz = cosf(yaw);
    if (out_s) *out_s = p.s;
    // along the kerb, clear of the pole; wider spacing in rain so umbrellas do not clip; clamped strictly onto pavement
    if (p.kind == BusStop) {
        const bool wet = rain > .12f;
        const float pitch = (wet ? 1.24f : .88f) * M;
        const float lead_clear = .95f * M;                  // rank 0 stands well clear of the stop pole and timetable board
        const float way_len = net_->ways[p.way].length;
        float l0 = 0, r0 = 0;
        const Spot q0 = net_->walk(p.way, p.s, 0, l0, r0);
        const float wx = sinf(q0.yaw), wz = cosf(q0.yaw);
        const float ux = fz, uz = -fx;                      // upstream along kerb
        float dir_s = ux * wx + uz * wz >= 0 ? 1.f : -1.f;
        float avail_up = dir_s > 0 ? way_len - .55f * M - p.s : p.s - .55f * M;
        float avail_dn = dir_s > 0 ? p.s - .55f * M : way_len - .55f * M - p.s;
        if (avail_up < 5.5f * M && avail_dn > avail_up) {
            dir_s = -dir_s;
            std::swap(avail_up, avail_dn);
        }
        const int cap_up = avail_up >= lead_clear ? 1 + int((avail_up - lead_clear) / pitch) : 0;
        const int cap_dn = avail_dn >= lead_clear ? 1 + int((avail_dn - lead_clear) / pitch) : 0;
        const int row_cap = (std::max)(1, cap_up + cap_dn);
        const int row = rank / row_cap, slot = rank % row_cap;
        float s_at = p.s;
        if (slot < cap_up) s_at = p.s + dir_s * (lead_clear + slot * pitch);
        else if (cap_dn > 0) s_at = p.s - dir_s * (lead_clear + (slot - cap_up) * pitch);
        else s_at = p.s + dir_s * (lead_clear + slot * pitch);
        s_at = clampf(s_at, .50f * M, (std::max)(.50f * M, way_len - .50f * M));
        float l = 0, r = 0;
        const Spot q = net_->walk(p.way, s_at, 0, l, r);
        const float nx = -cosf(q.yaw), nz = sinf(q.yaw);    // left of way
        const float row_back = (wet ? 1.05f : .72f) * M;
        const float back_d = .32f * M + row * row_back;
        const float rx = q.x - fx * back_d, rz = q.z - fz * back_d;
        // Start from the kerb edge (p.x, p.z) projected onto this way cross-section, then step back_d into pavement
        const float kerb_dd = (p.x - q0.x) * (-cosf(q0.yaw)) + (p.z - q0.z) * sinf(q0.yaw);
        const float back_n = (-fx) * nx + (-fz) * nz;
        const float margin = .30f * M;
        float dd = kerb_dd + back_n * back_d;
        (void)rx; (void)rz;
        dd = clampf(dd, -(std::max)(0.f, r - margin), (std::max)(0.f, l - margin));
        const Spot cl = net_->walk(p.way, s_at, dd, l, r);
        x = cl.x;
        z = cl.z;
        if (out_s) *out_s = s_at;
    } else {
        x = p.x - fx * rank * .4f * kBlock;
        z = p.z - fz * rank * .4f * kBlock;
    }
}
void Walkers::spot(int place, int rank, float& x, float& z, float& yaw) const {
    const Place& p = net_->places[place];
    if (lined(p.kind)) { queue_spot(place, rank, x, z, yaw, rain_); return; }
    yaw = p.yaw * (2 * kPi / 65536);
    float off = 0, on = 0;
    if (p.kind == Stall) {
        static constexpr float kAlong[] = {-.31f, .31f, -.93f, .93f};
        off = kAlong[rank & 3] * M;
        on = 1.18f * M;                                     // elbow to elbow before the boards, clear of sacks and crates
    } else if (p.kind == Bench) on = kSeatFront;
    else if (p.room == 2) off = (rank ? .5f : -.5f) * (p.kind == Grass ? 1.32f : .78f) * M;
    x = p.x + cosf(yaw) * off + sinf(yaw) * on;
    z = p.z + cosf(yaw) * on - sinf(yaw) * off;
    if (p.kind == Grass) yaw += rank ? -.42f : .42f;
}
void Walkers::arrive(Man& m, int me, const Scene& w) {
    const Net& n = *net_;
    const Place& p = n.places[m.place];
    m.vx = m.vz = 0;
    m.wait = 0;
    if (m.trip && m.act == city::ActSit && p.kind == Bench) {
        float x,z,yaw;
        spot(m.place,0,x,z,yaw);
        m.trip = false;
        m.ask = 0;
        m.doing = Stand;
        m.halt = true;
        if (taken_[m.place] || hypotf(x-m.x,z-m.z) > .8f*M || (w.free && !w.free(x,m.y,z))) {
            m.barred = true;
            m.act = city::ActWait;
        } else {
            m.seated = m.arrived = true;
            ++taken_[m.place];
            side_[m.place] |= 1;
            m.rank = 0;
            m.phase = 0;
            m.doing = Sit;
            m.extra &= ~(Umbrella | Bag);
            m.halt = false;
        }
        return;
    }
    if (m.trip) { m.trip = false; m.arrived = m.halt = true; m.doing = Stand; m.ask = 0; return; }       // the detour, not his day
    ++stats_.arrived;
    if (m.visit >= 0) {
        // Stop at the window or rail before going on with the day's book.
        if (p.kind == Stall) {
            if (milling_ >= kMilling) { errand(m, me, w); return; }
            ++milling_;
        }
        m.doing = Stand;
        m.until = span(m.id, 312, 14.f, 47.f);
        m.phase = 0;
        return;
    }
    // How far behind the day's plan? What was lost on the way he does not make up.
    if (m.with < 0) {
        Entry e[kDay];
        const int count = diary(m.id, w.day, e, kDay);
        const float hour = w.hour < 4 ? w.hour + 24 : w.hour;
        for (int k = count - 1; k > 0; --k)
            if (e[k].place == uint16_t(m.aim) && e[k].from <= hour) {
                done_[m.id] = uint16_t(w.day * 32 + k);
                Line l[kDay];
                if (m.there == Away && written(m.id, l, kDay) > k)          // and so are those with him
                    for (int i = 0; i < l[k].many; ++i) {
                        const uint32_t o = l[k].with[i];
                        if (o >= citizens_) continue;
                        Line q[kDay];
                        const int many = written(o, q, kDay);
                        for (int j = many - 1; j > 0; --j)
                            if (q[j].lead == int32_t(m.id) && q[j].from <= hour) { done_[o] = uint16_t(w.day * 32 + j); break; }
                        if (slot_[o] >= 0 && men_[slot_[o]].with == me) remove(slot_[o]);
                    }
                late_[m.id] = k + 1 == count
                                  ? 0.f
                                  : clampf(hour - e[k].from - walk_hours(e[k - 1].place, e[k].place, m.pace), 0.f, 3.f);
                break;
            }
    }
    if (m.there == Away) { remove(me); return; }
    if (p.kind == Stall && w.market_ready) {
        bool open_here = false;
        for (int i = 0; i < w.nboxes; ++i)
            if (w.boxes[i].stall && hypotf(w.boxes[i].x - p.x, w.boxes[i].z - p.z) < 3.8f * M) { open_here = true; break; }
        if (!open_here) { m.until = .01f; errand(m, me, w); return; }
    }
    const bool line = lined(p.kind);
    // A patch of grass may run right up to a buttress. Check the ground
    // from the hands behind him out past the heels before reserving it.
    const auto room = [&](int k) {
        const Place& q = n.places[k];
        if (line) return int(line_[k].size()) < (q.kind == BusStop ? (std::max)(int(q.room), 12) : int(q.room));
        if (taken_[k] >= holds(q, w)) return false;
        if (!w.free || (q.kind != Grass && q.kind != Bench)) return true;
        int rank = 0;
        while (rank < 7 && side_[k] >> rank & 1) ++rank;
        float x, z, yaw;
        spot(k, rank, x, z, yaw);
        const float y = n.height(x, z), fx = sinf(yaw), fz = cosf(yaw);
        if (!w.free(x, y, z) || !w.free(x + fx * M, y, z + fz * M)) return false;
        if (q.kind == Bench) {
            // A blocked approach behind a South Parade bench is not a
            // seat. If the back intervenes try a different free seat.
            if (k == m.place && !placing_ && (q.pad & 0xffe0) == 0xa0a0 &&
                hypotf(x-m.x,z-m.z) > .23f*M && out_[me].doing != Away) return false;
            return true;
        }
        // Monument viewpoints are on the public side of ruins, including
        // masonry without a physics hull. Leave the viewing area clear.
        for (uint16_t j : by_kind_[Monument]) {
            const Place& v = n.places[j];
            if (fabsf(q.x - v.x) < 7 * M && hypotf(q.x - v.x, q.z - v.z) < 7 * M) return false;
        }
        return w.free(x - fx * .45f * M, y, z - fz * .45f * M) &&
               w.free(x + fx * .5f * M, y, z + fz * .5f * M);
    };
    if (!room(m.place)) {
        // Somebody sits there. The next free one, if it is not far.
        int best = -1;
        float least = 16 * kBlock;
        if (m.tries < 3)
            for (uint16_t k : by_kind_[p.kind]) {
                const Place& q = n.places[k];
                const float d = hypotf(q.x - m.x, q.z - m.z);
                if (d < least && k != m.place && room(k)) {
                    least = d;
                    best = k;
                }
            }
        ++m.tries;
        if (best >= 0) { set_out(m, me, best); return; }
        if (mill(m, me, w)) return;
        m.doing = Stand;
        m.until = 6 + 10 * dice_.unit();
        return;
    }
    m.tries = 0;
    m.mills = false;
    m.seated = true;
    if (line) line_[m.place].push_back(int16_t(me));
    else {
        ++taken_[m.place];
        m.rank = 0;
        while (m.rank < 7 && side_[m.place] >> m.rank & 1) ++m.rank;
        side_[m.place] |= uint8_t(1u << m.rank);
    }
    m.doing = m.there;
    if (p.kind == Bench) {
        m.doing = Sit;
        m.extra &= ~(Umbrella | Bag);
    }
    if (p.kind == Grass) m.doing = Lie;
    m.until = p.kind == Phone ? 45 + 90 * dice_.unit() : p.kind == Post ? 5.f : p.kind == News ? 12.f : 0.f;
    m.phase = 0;
}
// No room at the boards. With somebody he stands in the middle of the aisle and has something to tell, alone he drifts from stall to
// stall; now and then he looks whether there is room again. false: he has nothing more to do here.
bool Walkers::mill(Man& m, int me, const Scene& w) {
    const Net& n = *net_;
    if (m.with >= 0 || m.place < 0 || n.places[m.place].kind != Stall || (!m.mills && milling_ >= kMilling)) return false;
    Entry e[kDay];
    const int count = diary(m.id, w.day, e, kDay), k = now_line(e, count, (w.hour < 4 ? w.hour + 24 : w.hour) - late_[m.id]);
    if (n.places[e[k].place].kind != Stall) return false;
    int with = 0;
    bool room = true;                                       // never two knots side by side: somewhere across there is a way through
    for (size_t i = 0; i < men_.size(); ++i) {
        const Man& o = men_[i];
        if (o.doing == Away || int(i) == me) continue;
        with += o.with == me;
        room = room && !(o.mills && o.with < 0 && o.doing == Stand && hypotf(o.x - m.x, o.z - m.z) < 2.6f * M);
    }
    if (!m.mills) ++milling_;
    m.mills = true;
    m.tries = 0;
    if (room && taken_[m.place] >= holds(n.places[m.place], w) && (with || dice_.unit() < .2f)) { m.doing = Stand; m.until = 14 + 26 * dice_.unit(); return true; }
    // On to another stall, by lot: one with room at the boards rather, a near one rather, and only one that is open. Not the first in the
    // list nor the one nearest her: then they all stood in one knot by her and the stalls at the edge sold to nobody.
    int next = -1;
    float seen = 0;
    for (uint16_t q : by_kind_[Stall]) {
        const Place& p = n.places[q];
        const float d = hypotf(p.x - m.x, p.z - m.z);
        if (q == m.place || d < 2 * M || d > 30 * M) continue;
        const float likes = (taken_[q] < holds(p, w) ? 1.f : .1f) * (d < 12 * M ? 1.f : .45f);
        bool open = !w.market_ready;
        for (int i = 0; i < w.nboxes && !open; ++i) open = w.boxes[i].stall && hypotf(w.boxes[i].x - p.x, w.boxes[i].z - p.z) < 3.8f * M;
        if (!open) continue;
        seen += likes;
        if (dice_.unit() * seen < likes) next = q;
    }
    if (next < 0) return false;
    set_out(m, me, next);
    return true;
}
void Walkers::errand(Man& m, int me, const Scene& w) {
    if (m.with >= 0) return;
    if (m.visit >= 0) {
        --visiting_[m.visit];
        m.visit = m.aim = -1;
        // Keep his work clothes until he has gone indoors.
        out_[me].visit = 0;
    }
    Entry e[kDay];
    const int count = diary(m.id, w.day, e, kDay);
    float hour = (w.hour < 4 ? w.hour + 24 : w.hour) - late_[m.id];
    int k = now_line(e, count, hour);
    // After the place he is at, if his day goes on.
    if (e[k].place == uint16_t(m.aim) && m.until > 0 && k + 1 < count) {
        late_[m.id] = (std::min)(0.f, late_[m.id]);
        ++k;
    } else if (e[k].place == uint16_t(m.aim)) return;
    m.purpose = e[k].purpose;
    m.there = e[k].doing;
    m.tries = 0;
    m.mills = false;
    m.aim = int16_t(e[k].place);
    m.line = uint16_t(k);
    Line l[kDay];
    if (written(m.id, l, kDay) > k) company(m, me, l[k]);
    if (m.with < 0) set_out(m, me, e[k].place);
}
// The next line of his day has others in it, or he has others in his: they join up if they are near each other, and part.
void Walkers::company(Man& m, int me, const Line& l) {
    const auto near_ = [&](const Man& o) { return hypotf(o.x - m.x, o.z - m.z) < 6 * kBlock; };
    if (l.lead >= 0) {
        const int s = slot_of(uint32_t(l.lead));
        if (s >= 0 && s != me && men_[s].with < 0 && near_(men_[s])) {
            leave_place(m, me);
            m.with = int16_t(s);
            m.party = chance(m.id, 13) < .5f ? .85f : -.85f;
            m.doing = Walk;
            m.nleg = m.leg = 0;
        }
        return;
    }
    const auto mine = [&](uint32_t id) { for (int i = 0; i < l.many; ++i) if (l.with[i] == id) return true; return false; };
    for (size_t i = 0; i < men_.size(); ++i) {
        Man& o = men_[i];
        if (o.doing == Away || int(i) == me) continue;
        if (o.with == me && !mine(o.id)) {                  // goes home alone from here
            o.with = -1;
            o.nleg = o.leg = 0;
            o.last = false;
            o.place = o.aim = m.place;
            o.doing = Stand;
            o.until = .5f;
        } else if (o.with < 0 && mine(o.id) && near_(o) && o.fear <= 0) {
            leave_place(o, int(i));
            o.with = int16_t(me);
            o.party = o.id & 1 ? .85f : -.85f;
            o.doing = Walk;
            o.nleg = o.leg = 0;
        }
    }
}
bool Walkers::hold(uint32_t citizen, float x, float z, float seconds) {
    const int s = slot_of(citizen);
    if (s < 0) return false;
    Man* m = &men_[s];
    if (m->fear > 0 || m->doing == Run || m->doing == Board || m->doing == Cower) return false;
    m->fx = x;
    m->fz = z;
    if (m->with >= 0) m = &men_[m->with];                   // the one he goes with waits for him
    if (m->seated || m->over >= 0) return m->over < 0;      // from his bench he only looks up; on the road he does not stop
    if (m->doing != Talk) { m->vx = m->vz = 0; m->phase = 0; }
    m->doing = Talk;
    m->until = seconds;
    m->fx = x;
    m->fz = z;
    m->chat = 90;
    return true;
}

void Walkers::linger(uint32_t citizen, float seconds) {
    const int s = slot_of(citizen);
    if (s >= 0 && men_[s].doing == Talk && men_[s].with < 0) men_[s].until = (std::max)(men_[s].until, seconds);
}

void Walkers::stand(Man& m, int me, const Scene& w, float dt) {
    Net& n = *net_;
    m.wait += dt;
    m.phase += dt;
    float x = m.x, z = m.z, yaw = m.yaw;
    if (m.with >= 0) {
        const Man& a = men_[m.with];
        if (a.doing == Walk || a.doing == Hurry || a.doing == Run || a.doing == WaitKerb) { m.doing = Walk; return; }
        if (a.seated && a.place >= 0 && n.places[a.place].kind == BusStop) {       // distinct clamped pavement slot in the bus stop queue
            int cidx = 0;
            for (size_t j = 0; j < size_t(me); ++j)
                if (men_[j].doing != Away && men_[j].with >= 0 && men_[men_[j].with].seated && men_[men_[j].with].place == a.place) ++cidx;
            queue_spot(a.place, int(line_[a.place].size()) + cidx, x, z, yaw, w.rain);
        }
        yaw = atan2f(a.x - m.x, a.z - m.z);
        if (a.seated && a.place >= 0 && n.places[a.place].kind == BusStop) yaw = n.places[a.place].yaw * (2 * kPi / 65536);
        float ax, az;
        if (m.act != minds::kActNone && m.look == minds::LookAt && will_.where && will_.where(m.at, ax, az) && hypotf(ax - m.x, az - m.z) > .5f * M) yaw = atan2f(ax - m.x, az - m.z);
    } else if (m.seated && m.place >= 0) {
        const Place& p = n.places[m.place];
        if (p.kind == Stall && w.market_ready) {          // folded up: he goes on
            bool open_here = false;
            for (int i = 0; i < w.nboxes; ++i)
                if (w.boxes[i].stall && hypotf(w.boxes[i].x - p.x, w.boxes[i].z - p.z) < 3.8f * M) { open_here = true; break; }
            if (!open_here) { leave_place(m, me); m.until = .01f; errand(m, me, w); return; }
        }
        if (!lined(p.kind)) spot(m.place, m.rank, x, z, yaw);
        if (lined(p.kind)) {
            const auto& q = line_[m.place];
            m.rank = int16_t(std::find(q.begin(), q.end(), int16_t(me)) - q.begin());
            queue_spot(m.place, m.rank, x, z, yaw, w.rain);
            if (p.kind != BusStop) m.doing = m.rank ? uint8_t(Queue) : p.kind == Phone ? uint8_t(Call) : uint8_t(Queue);
            if (p.kind == BusStop && p.link >= 0) {
                StopBoard& h = n.halt[p.link];
                if (h.bus >= 0 && m.rank == 0 && h.seats > 0) {
                    m.doing = Board;
                    h.boarding = 2;
                    m.stare += dt;
                    if (h.dx != 0.f || h.dz != 0.f) { x = h.dx; z = h.dz; yaw = atan2f(x - m.x, z - m.z); }
                    else { x = p.x + sinf(yaw) * .45f * kBlock; z = p.z + cosf(yaw) * .45f * kBlock; }
                    if (m.stare > 1.5f || hypotf(x - m.x, z - m.z) < .50f * M) {
                        h.seats = (std::max)(0.f, h.seats - 1.f);
                        late_[m.id] = 0;
                        // companions board together rather than being left stranded at the stop
                        for (size_t j = 0; j < men_.size(); ++j)
                            if (int(j) != me && men_[j].doing != Away && men_[j].with == me) {
                                h.seats = (std::max)(0.f, h.seats - 1.f);
                                late_[men_[j].id] = 0;
                                remove(int(j));
                            }
                        remove(me);
                        return;
                    }
                } else { m.doing = Queue; m.stare = 0; }
            } else if (m.rank == 0 && (m.until -= dt) <= 0) {
                m.until = .01f;
                errand(m, me, w);
                return;
            }
        } else if (((w.rain > .3f && (m.doing == Sit || m.doing == Lean)) || (!w.picnic && m.doing == Lie)) &&
                   m.wait > 1 + 3 * chance(m.id, 31)) {
            m.until = .01f;
            errand(m, me, w);
            return;
        }
    } else if (m.doing == Gape || m.doing == Talk || m.doing == Cower) {
        m.until -= dt;
        if (m.doing == Gape) yaw = atan2f(m.fx - m.x, m.fz - m.z);
        else if (m.doing == Talk) yaw = atan2f(m.fx - m.x, m.fz - m.z);
        if (m.until <= 0) { m.doing = Walk; if (m.place >= 0 && !m.nleg && !m.last) set_out(m, me, m.place); return; }
    } else if (m.doing == Stand && m.visit >= 0 && m.until > dt) {
        m.until -= dt;
        const Place& p = n.places[m.visit];
        yaw = p.yaw * (2*kPi/65536) + (doorway(p.kind) ? kPi : 0.f);
    } else if (m.doing == Stand && (m.until -= dt) <= 0) {
        if (m.mills && mill(m, me, w)) return;
        m.until = .01f;
        errand(m, me, w);
        if (m.doing == Stand) m.until = 8;
        return;
    }
    const Walker& showing = out_[me];
    if (showing.facing >= 0 && (m.doing == Talk || m.doing == Stand) && !m.halt) {
        const auto& other = men_[showing.facing];
        if (other.doing == Talk || other.doing == Stand) {
            x = m.ring_x; z = m.ring_z;
            yaw = atan2f(other.x - m.x, other.z - m.z);
        }
    }
    // Shuffles to his spot, turns his face. Keep bus-stop queue slots cleanly separated and clear of the pole.
    float dx = x - m.x, dz = z - m.z;
    const int stop_place = m.place >= 0 && n.places[m.place].kind == BusStop ? m.place
                           : (m.with >= 0 && men_[m.with].place >= 0 && n.places[men_[m.with].place].kind == BusStop ? men_[m.with].place : -1);
    if (stop_place >= 0 && (m.doing == Queue || (m.with >= 0 && men_[m.with].doing == Queue))) {
        const Place& sp = n.places[stop_place];
        const float min_d = (w.rain > .12f ? 1.02f : .62f) * M;
        const float py = sp.yaw * (2 * kPi / 65536), ux = cosf(py), uz = -sinf(py);     // along-kerb tangent
        for (size_t j = 0; j < men_.size(); ++j) {
            if (int(j) == me) continue;
            const Man& o = men_[j];
            if (o.doing == Away) continue;
            const int o_pl = o.place >= 0 && n.places[o.place].kind == BusStop ? o.place
                             : (o.with >= 0 && men_[o.with].place >= 0 ? men_[o.with].place : -1);
            if (o_pl != stop_place) continue;
            const float ox = m.x - o.x, oz = m.z - o.z, od = hypotf(ox, oz);
            if (od < min_d) {
                const float along = ox * ux + oz * uz;
                const float sgn = fabsf(along) > 1.f ? (along > 0.f ? 1.f : -1.f) : (me > int(j) ? 1.f : -1.f);
                const float push = (min_d - od) * .65f;
                dx += ux * sgn * push;
                dz += uz * sgn * push;
            }
        }
        // Never allow repulsion to push anyone onto the bus-stop pole
        const float px = m.x - sp.x, pz = m.z - sp.z, pd = hypotf(px, pz);
        if (pd < .52f * M) {
            const float sgn = (px * ux + pz * uz) >= 0.f ? 1.f : -1.f;
            dx += ux * sgn * (.58f * M - pd);
            dz += uz * sgn * (.58f * M - pd);
        }
    }
    const float d = hypotf(dx, dz), go = (std::min)(d, (m.by.rest > 0 ? 0.f : minds_her(w) ? .45f : m.doing == Board ? 1.15f : .95f) * M * dt);
    if (d > 1) {
        const float nx_ = m.x + dx / d * go, nz_ = m.z + dz / d * go;
        if (!(n.lies(nx_, nz_) & 16)) { m.x = nx_; m.z = nz_; }
    }
    for (int i = 0; i < w.nboxes; ++i) {
        const auto& b = w.boxes[i];
        const float rx = m.x - b.x, rz = m.z - b.z;
        const float f = rx * b.fx + rz * b.fz, s = rx * b.fz - rz * b.fx;
        const float along = b.hd + kRadius + .06f * M - fabsf(f), across = b.hw + kRadius + .06f * M - fabsf(s);
        if (along > 0 && across > 0) {
            if (along < across) { const float p_ = copysignf(along, f); m.x += p_ * b.fx; m.z += p_ * b.fz; }
            else { const float p_ = copysignf(across, s); m.x += p_ * b.fz; m.z -= p_ * b.fx; }
        }
    }
    if (m.doing != Sit && m.doing != Lie) dodge_traffic(m, w, dt);
    m.vx = m.vz = 0;
    const float turn_rate = m.doing == Queue ? 5.5f : 3.f;
    m.yaw += clampf(turn_to(m.yaw, yaw), -turn_rate * dt, turn_rate * dt);
    // Time to go on?
    if (m.with < 0 && m.place >= 0 && m.seated && (tick_ + uint32_t(me)) % 32 < uint32_t(m.every) &&
        n.places[m.place].kind != BusStop)
        errand(m, me, w);
}

// ------------------------------------------------------------------------------------------------ a step on foot
void Walkers::steer(Man& m, int me, const Scene& w, float dt, float px, float pz, float top, bool walls, float left,
                    float right, float nx, float nz, float d) {
    // Everybody within a few steps.
    struct Near { float d2; int k; } near_[7];
    int count = 0;
    const int cx = int(m.x / kCell), cz = int(m.z / kCell);
    const float look = 3.4f * M;
    for (int i = (std::max)(cx - 1, 0); i <= (std::min)(cx + 1, kCells - 1); ++i)
        for (int j = (std::max)(cz - 1, 0); j <= (std::min)(cz + 1, kCells - 1); ++j)
            for (int32_t k = cell_[size_t(i) * kCells + j]; k >= 0; k = next_[k]) {
                if (k == me) continue;
                const Man& o = men_[k];
                const float dx = o.x - m.x, dz = o.z - m.z, d2 = dx * dx + dz * dz;
                if (d2 > look * look) continue;
                // Those behind him are not his business.
                if (dx * m.vx + dz * m.vz < 0 && d2 > .9f * M * .9f * M) continue;
                if (count == 7 && d2 >= near_[6].d2) continue;
                if (walkbridge::apart(*net_, m.way, out_[me].now.y, o.way, out_[k].now.y)) continue; // JOY wheels
                int at = count < 7 ? count++ : 6;
                for (; at && near_[at - 1].d2 > d2; --at) near_[at] = near_[at - 1];
                near_[at] = {d2, int(k)};
            }
    Half h[28];                                             // two walls, seven who are near, prams/trolleys, shunned, player, stills, stall boxes, nearby vehicles/bikes
    int n = 0;
    if (walls) {                                            // v . n <= room / time, on both sides
        const float t = 1 / .45f;
        const float l = (std::max)(left - d, 0.f) * t, r = (std::max)(right + d, 0.f) * t;
        h[n++] = {{nx * l, nz * l}, {-nz, nx}};
        h[n++] = {{-nx * r, -nz * r}, {nz, -nx}};
    }
    const int fixed = n;
    const V v{m.vx, m.vz};
    const auto line = [&](V rel, V vel, float rad, float share, float tau) {
        const float d2 = dot(rel, rel), inv = 1 / tau;
        const V u0 = v - vel;
        Half q;
        V u;
        if (d2 > rad * rad) {
            const V wv = u0 - rel * inv;
            const float wl = dot(wv, wv), dp = dot(wv, rel);
            if (dp < 0 && dp * dp > rad * rad * wl) {
                const float l = sqrtf(wl) + 1e-3f;
                const V unit = wv * (1 / l);
                q.d = {unit.z, -unit.x};
                u = unit * (rad * inv - l);
            } else {
                const float leg = sqrtf(d2 - rad * rad);
                if (det(rel, wv) > 0) q.d = V{rel.x * leg - rel.z * rad, rel.x * rad + rel.z * leg} * (1 / d2);
                else q.d = V{rel.x * leg + rel.z * rad, -rel.x * rad + rel.z * leg} * (-1 / d2);
                u = q.d * dot(u0, q.d) - u0;
            }
        } else {
            const float it = 1 / (std::max)(dt, .1f);
            const V wv = u0 - rel * it;
            const float l = sqrtf(dot(wv, wv)) + 1e-3f;
            const V unit = wv * (1 / l);
            q.d = {unit.z, -unit.x};
            u = unit * (rad * it - l);
        }
        q.p = v + u * share;
        h[n++] = q;
    };
    for (int i = 0; i < count; ++i) {
        const Man& o = men_[near_[i].k];
        const bool friend_ = o.with == me || m.with == near_[i].k || o.with >= 0 && o.with == m.with;
        const bool still = o.doing != Walk && o.doing != Hurry && o.doing != Run;
        const bool o_pram = o.as == city::ActPram || o.act == city::ActPram;
        const bool o_trol = o.as == city::ActTrolley || o.act == city::ActTrolley;
        const bool m_wide = m.as == city::ActPram || m.act == city::ActPram || m.as == city::ActTrolley || m.act == city::ActTrolley;
        const bool wide = m_wide || o_pram || o_trol || m.as == city::ActDog || o.as == city::ActDog;
        // Impatience shortens the look ahead. It never makes people intangible.
        const float rad = (o.doing == Lie ? 1.f : (o.extra & m.extra & Umbrella) ? 1.14f :
                           wide ? .92f : friend_ ? .45f : m.bold ? .49f : .59f) * M;
        const float share = still ? 1.f : o.over >= 0 && m.over < 0 ? .8f : m.over >= 0 && o.over < 0 ? .2f : .5f;
        line({o.x - m.x, o.z - m.z}, {o.vx, o.vz}, rad, share, friend_ || m.bold ? .85f : 1.65f);
        if ((o_pram || o_trol) && n < 24) {
            const float off = (o_pram ? .62f : .75f) * M;
            const float bx = o.x + sinf(o.yaw) * off, bz = o.z + cosf(o.yaw) * off;
            line({bx - m.x, bz - m.z}, {o.vx, o.vz}, .48f * M + kRadius, 1.f, 1.4f);
        }
    }
    if (nshun_) {        // A helper may pass the cordon but still gives the gun a wide berth.
        float least = kNowhere;
        V rel{0, 0};
        for (int i = 0; i < nshun_; ++i) {
            if (!shun_[i].moves && (m.near_ || (m.with >= 0 && men_[m.with].near_))) continue;
            const V to{shun_[i].x - m.x, shun_[i].z - m.z};
            const float d2 = dot(to, to), gap = sqrtf(d2) - shun_[i].r;
            if (gap < least && gap < 5 * M) { least = gap; rel = to; }
        }
        if (least < 5 * M) { const float now = sqrtf(dot(rel, rel)), rad = (std::min)(m.slips ? 1.6f * M : now - least, now - .12f * M); if (rad > .3f * M) line(rel, {0, 0}, rad, 1.f, 2.2f); }
    }
    if (w.person && !minds_her(w)) {                        // the player in a car: they do all the giving way
        const V rel{w.px - m.x, w.pz - m.z};
        const float rad = (std::max)(w.phalf, (std::min)(w.plen, 2.2f * w.phalf)) + kRadius + .1f * M;
        if (dot(rel, rel) < (6 * M + rad) * (6 * M + rad)) line(rel, {w.pvx, w.pvz}, rad, 1.f, 1.6f);
    }
    for (int i = 0, most = 0; i < w.stills && most < 2; ++i) {
        const V rel{w.still[i].x - m.x, w.still[i].z - m.z};
        if (dot(rel, rel) > 5 * M * 5 * M) continue;
        line(rel, {0, 0}, 2 * kRadius + .1f * M, 1.f, 1.8f);
        ++most;
    }
    for (int i = 0, bmost = 0; i < w.nboxes && bmost < 3 && n < 21; ++i) {
        const auto& b = w.boxes[i];
        const float rx = m.x - b.x, rz = m.z - b.z;
        if (rx * rx + rz * rz > 6.5f * M * 6.5f * M) continue;
        const float along = clampf(rx * b.fx + rz * b.fz, -b.hd, b.hd);
        const float over = clampf(rx * b.fz - rz * b.fx, -b.hw, b.hw);
        const float px_ = b.x + along * b.fx + over * b.fz, pz_ = b.z + along * b.fz - over * b.fx;
        const V rel{px_ - m.x, pz_ - m.z};
        if (dot(rel, rel) > 3.2f * M * 3.2f * M) continue;
        line(rel, {0, 0}, kRadius + .18f * M, 1.f, 1.4f);
        ++bmost;
    }
    V want{px, pz};
    // Vehicles, bicycles, motorbikes, parked cars and pushed bicycles: hear or see coming, step aside or wait,
    // never turn into an oncoming one, and curve cleanly around a stopped one blocking the way.
    if (!vehs_.empty()) {
        const int vcx = int(clampf(m.x / kVCell, 0.f, kVCells - 1.f));
        const int vcz = int(clampf(m.z / kVCell, 0.f, kVCells - 1.f));
        const float my = out_[me].now.y;
        const float mfx = sinf(m.yaw), mfz = cosf(m.yaw);
        const bool on_road = m.crossing || m.over >= 0 || (net_->lies(m.x, m.z) & 8) != 0;
        int vadded = 0;
        for (int vi = (std::max)(vcx - 1, 0); vi <= (std::min)(vcx + 1, kVCells - 1); ++vi)
            for (int vj = (std::max)(vcz - 1, 0); vj <= (std::min)(vcz + 1, kVCells - 1); ++vj)
                for (int16_t vk = vcell_[size_t(vi) * kVCells + size_t(vj)]; vk >= 0; vk = vnext_[size_t(vk)]) {
                    const VehBox& b = vehs_[size_t(vk)];
                    if (fabsf(b.y - my) > 700.f) continue;
                    const float rx = m.x - b.x, rz = m.z - b.z;
                    const float reach = b.rad + (b.speed > .55f * M ? 9.5f : 3.6f) * M;
                    if (rx * rx + rz * rz > reach * reach) continue;
                    const float along = rx * b.sn + rz * b.cs;
                    const float side = rx * b.cs - rz * b.sn;        // + right of vehicle, - left
                    const float cl_a = clampf(along, -b.rear, b.front);
                    const float cl_s = clampf(side, -b.half, b.half);
                    const float qx = b.x + b.sn * cl_a + b.cs * cl_s;
                    const float qz = b.z + b.cs * cl_a - b.sn * cl_s;
                    const float dist_s = hypotf(m.x - qx, m.z - qz);
                    if (b.speed > .55f * M && along > -b.rear - .4f * M &&
                        along < b.front + b.speed * 2.2f + 4.5f * M && fabsf(side) < b.half + 2.0f * M) {
                        const float dcenter = (std::max)(hypotf(rx, rz), 1.f);
                        const bool sees = (-rx * mfx - rz * mfz) > -.25f * dcenter || dcenter < 4.5f * M;
                        const bool hears = b.bell || b.kind == 0 || b.kind == 2 || dcenter < 4.8f * M;
                        if (sees || hears) {
                            const float lat_w = want.x * b.cs - want.z * b.sn;
                            if (fabsf(side) > b.half + .42f * M) {
                                // Clear of its sweep: do not turn or step into its path
                                const bool heading_in = lat_w * side < 0.f &&
                                    (fabsf(side) < b.half + 1.35f * M || on_road ||
                                     (net_->lies(m.x + want.x * .6f, m.z + want.z * .6f) & 8) != 0);
                                if (heading_in) {
                                    const float lon_w = want.x * b.sn + want.z * b.cs;
                                    const float keep = m.fear > 0 ? .9f : .35f;
                                    want = {b.sn * lon_w * keep, b.cs * lon_w * keep};
                                }
                            } else if (along > b.front - .4f * M) {
                                // Inside its approaching corridor: step aside to whichever side is safe
                                float dir = side >= 0.f ? 1.f : -1.f;
                                if (!safe_spot(m, m.x + b.cs * dir * .85f * M, m.z - b.sn * dir * .85f * M, w, on_road))
                                    dir = -dir;
                                if (safe_spot(m, m.x + b.cs * dir * .65f * M, m.z - b.sn * dir * .65f * M, w, on_road)) {
                                    const float sp_e = m.fear > 0 ? top : (std::min)(top, 1.8f * M);
                                    want = {b.cs * dir * sp_e, -b.sn * dir * sp_e};
                                }
                            }
                            if (dist_s < 5.0f * M && vadded < 5 && n < 27) {
                                line({qx - m.x, qz - m.z}, {b.vx, b.vz}, kRadius + .20f * M, 1.f, 1.35f);
                                ++vadded;
                            }
                            continue;
                        }
                    }
                    if (dist_s < (m.fear > 0 ? 1.8f : 3.2f) * M) {
                        if (vadded < 5 && n < 27) {
                            line({qx - m.x, qz - m.z}, {b.vx, b.vz}, kRadius + .18f * M, 1.f, 1.25f);
                            ++vadded;
                        }
                        // Stopped or slow vehicle across the walker's path: curve smoothly round its nearer bumper
                        const float wl = hypotf(want.x, want.z);
                        if (dist_s < 2.2f * M && wl > .15f * M && b.speed <= 1.0f * M &&
                            (qx - m.x) * want.x + (qz - m.z) * want.z > .20f * (std::max)(dist_s, 1.f) * wl &&
                            along > -b.rear - .35f * M && along < b.front + .35f * M && fabsf(side) > b.half - .12f * M) {
                            const float to_rear = along + b.rear + .75f * M;
                            const float to_front = b.front + .75f * M - along;
                            // Prefer behind the rear bumper unless the front bumper is notably closer
                            float end_dir = to_rear <= to_front + 1.2f * M ? -1.f : 1.f;
                            if (!safe_spot(m, m.x + b.sn * end_dir * .9f * M, m.z + b.cs * end_dir * .9f * M, w, true))
                                end_dir = -end_dir;
                            const float out_dir = side >= 0.f ? 1.f : -1.f;
                            const float push_out = dist_s < .55f * M ? .45f : .12f;
                            const float tx_ = b.sn * end_dir + b.cs * out_dir * push_out;
                            const float tz_ = b.cs * end_dir - b.sn * out_dir * push_out;
                            const float tl = (std::max)(hypotf(tx_, tz_), 1e-3f);
                            want = {tx_ / tl * wl, tz_ / tl * wl};
                        }
                    }
                }
    }
    if (m.by.live && m.fear <= 0) {                         // she is near, on foot: city_crowd.h
        const float l = hypotf(want.x, want.z);
        const float side = l > 1 ? (nx * want.z - nz * want.x) / l : 0.f;         // is the way's left on his right?
        const float a = (std::max)(left - d, 0.f), b = (std::max)(right + d, 0.f);
        const auto go = gives(m, me, w, dt, want.x, want.z, side > 0 ? b : a, side > 0 ? a : b);
        want = {go.x, go.z};
    }
    V out;
    const int bad = solve2(h, n, top, want, false, out);
    if (bad < n) solve3(h, n, fixed, bad, top, out);
    // Legs do not change their minds at once.
    const float grip = m.doing == Run ? 9 * M : 4.5f * M;
    const V dv = out - v;
    const float l = sqrtf(dot(dv, dv)), most = grip * dt;
    const V now = l > most ? v + dv * (most / l) : out;
    m.vx = now.x;
    m.vz = now.z;
}

// Back to his own way after whatever kept him.
void Walkers::let_go(Man& m, int me) {
    const bool stood = m.halt;
    m.halt = m.trip = m.goal = m.hid = false;
    m.off = 0;
    if (stood && m.doing == Stand) m.doing = Walk;
    if (m.aside) {
        m.aside = false;
        if (m.with < 0 && m.aim >= 0 && m.fear <= 0) set_out(m, me, m.aim);
    }
}
void Walkers::heed(Man& m, int me, const Scene& w, float dt) {
    m.ask -= dt;
    if (m.ask > 0 && !will_.call()[me]) return;
    // Keep the doorway occupied until it is out of sight on the way back too.
    if (m.hid && m.aside && !hidden(w,m.x,m.z,0)) { m.ask=.25f; return; }
    const minds::Move v = will_.move(me, w.minute);
    const Net& n = *net_;
    m.act = v.act;
    const bool seat = v.act == city::ActWalk && v.as == city::ActSit && minds::at_place(v.at);
    m.as = seat ? minds::kActNone : v.as;
    if (seat) m.act = city::ActSit;
    m.manner = v.manner;
    m.look = v.look;
    m.at = v.at;
    m.card = v.card;
    m.arrived = m.barred = false;
    m.ask = clampf(v.seconds, .1f, 240.f);
    bool walks = m.halt || m.doing == Walk || m.doing == Hurry;
    // On the road one goes on to the other side first; whoever is on duty has no time for that.
    const bool road = !v.into && (m.over >= 0 || (m.crossing && m.doing != WaitKerb) || n.ways[m.way].kind == Over);
    if (v.at >= 0 && v.at & minds::kOffAt) {                // away from there, or up to it
        if (!road) set_off(m, me, v, walks);
        else { m.act = minds::kActNone; m.haste = v.haste; m.ask = .4f; }       // off the road first
        return;
    }
    if (m.off && m.own_ && v.act == minds::kActNone && !v.up) { m.act = minds::kActNone; return; }          // he is on his way out of there
    if (m.off) { m.off = 0; m.slips = m.own_ = false; m.nleg = m.leg = 0; m.last = false; }
    m.haste = v.haste;
    m.brisk = v.pace * M;
    m.near_ = v.into;
    m.shy = v.off * M;
    if (v.up && !road && (!walks || m.with >= 0)) { rouse(m, me); walks = true; }
    if (m.doing == Lie) { m.act = minds::kActNone; return; }
    if (!walks || m.with >= 0 || road) {                    // at the kerb, on a bench, beside somebody: he only looks it
        if (road && m.with < 0) m.act = minds::kActNone;
        m.goal = m.trip = m.hid = false;
        return;
    }
    if (v.act == city::ActFlee) {                          // he, and nobody else
        float x = m.x, z = m.z;
        m.act = minds::kActNone;
        if (will_.where(v.at, x, z)) flee(m, me, x, z);
        return;
    }
    const bool place = minds::at_place(v.at);
    if (v.act == minds::kActInside || (v.act == city::ActWalk && place)) {
        const Place& p = n.places[place ? minds::at_number(v.at) : (std::max)(int(m.place), 0)];
        const bool door = v.act == minds::kActInside && v.up;
        const bool here = !seat && hypotf(p.x - m.x, p.z - m.z) < (door ? .65f : 1.7f) * M;
        m.hid = v.act == minds::kActInside && here && (!door || (doorway(p.kind) && hidden(w,m.x,m.z,0)));
        if (door && here) m.aside = true;
        if (here) { m.halt = true; m.doing = Stand; m.vx = m.vz = 0; m.arrived = v.act == city::ActWalk; if (m.arrived) m.ask = 0; return; }
        if (!place) return;
        m.halt = false;
        if (m.trip && !m.goal && m.place == int16_t(minds::at_number(v.at)) && (m.nleg || m.last)) return;           // on his way there
        set_out(m, me, minds::at_number(v.at));
        m.aside = m.trip = true;
        return;
    }
    m.hid = false;
    if (v.act == city::ActWalk) {                           // up to somebody, to where it happened, or a few steps back
        // Back only as far as the pavement goes on which he is: never over the road he has just crossed.
        const float room = (std::min)(7 * M, (m.back ? n.ways[m.way].length - m.s : m.s) - 1.5f * M);
        float x = m.x - sinf(m.yaw) * room, z = m.z - cosf(m.yaw) * room;
        if (v.at == minds::kBackAt && room < 2 * M) { m.act = minds::kActNone; let_go(m, me); return; }
        m.goal = v.at == minds::kBackAt || will_.where(v.at, x, z);
        m.gx = x; m.gz = z;
        m.gr = v.at == minds::kBackAt ? .6f * M : v.reach > 0 ? v.reach * M : v.into || minds::at_slot(v.at) ? 1.15f * M : 1.9f * M;
        m.trip = m.halt = false;
        m.aside = true;                                     // from there he looks for his way anew
        if (m.doing == Stand) m.doing = Walk;
        m.act = minds::kActNone;
        return;
    }
    m.goal = m.trip = false;
    if (v.act == minds::kActNone) { let_go(m, me); return; }
    m.halt = true;
    m.doing = Stand;
    m.vx = m.vz = 0;
}
void Walkers::think(Man& m, int me, const Scene& w, float dt) {
    Net& n = *net_;
    m.ox = m.x;
    m.oz = m.z;
    m.oyaw = m.yaw;
    m.fear = (std::max)(0.f, m.fear - dt);
    m.chat = (std::max)(0.f, m.chat - dt);
    // FEEL: one owner while running. Keep the family link and use the normal shoulder and scenery checks.
    fight::Flight step;
    if (fight::flight(m.id,m.x,out_[me].now.y,m.z,w,m.with>=0 ? &out_[m.with] : nullptr,step)) {
        if (step.first) {
            if (m.with<0) rouse(m,me);
            m.off=m.haste=0; m.card=0; m.halt=m.trip=m.goal=m.hid=m.crossing=false;
            m.fear=m.vx=m.vz=0; m.look=minds::LookAhead;
        }
        if (step.done) {
            m.doing=Walk; m.at=-1; m.act=m.as=minds::kActNone; m.ask=m.brisk=0;
            way_at(m.x,m.z,12*M,m.way,m.s); let_go(m,me);
        } else {
            m.at=fight::origin+int(m.id); m.act=step.act; m.as=minds::kActNone;
            m.doing=Stand; m.vx=m.vz=0;
            if (!step.x && !step.z) return;
            const float turn=turn_to(m.yaw,atan2f(step.x,step.z));
            m.yaw+=clampf(turn,-10*dt,10*dt);
            if (!step.pace || fabsf(turn)>1.25f) { fight::stride(m.id,0);return; }
            m.doing=Run; m.as=step.family ? city::ActWithChild : (m.extra & Child) && m.with>=0 ? city::ActChildAlong : city::ActRun;
            m.vx=step.x*step.pace*M; m.vz=step.z*step.pace*M;
            m.x+=m.vx*dt; m.z+=m.vz*dt;
            space(m,me,w,dt);
            if (!fight::footfall(m.id,m.ox,m.oz,m.x,m.z,w)) {m.x=m.ox;m.z=m.oz;}
            m.vx=(m.x-m.ox)/dt;m.vz=(m.z-m.oz)/dt;
            const float speed=hypotf(m.vx,m.vz)/M;
            if (speed<.85f) {m.doing=Stand; m.as=minds::kActNone; m.act=city::ActCower;}
            m.phase+=dt*speed/2.3f; fight::stride(m.id,speed);
            return;
        }
    }
    if (will_.move && m.fear <= 0 && m.doing != Run && m.doing != Board && m.doing != Cower && (m.doing != Lie || will_.call()[me])) heed(m, me, w, dt);
    else if (m.halt || m.aside || m.act != minds::kActNone || m.as != minds::kActNone) { m.act = m.as = minds::kActNone; m.at = -1; if (m.fear > 0) { m.halt = m.trip = m.goal = m.hid = m.aside = false; m.off = m.haste = 0; } else if (m.doing != Lie) let_go(m, me); }
    if (m.halt && m.doing != Stand) m.halt = m.hid = false;                                // something stronger has come
    if (m.halt) {
        m.phase += dt;
        if (nshun_ && m.with < 0 && !m.near_ && !m.hid) make_room(m, me, dt);
        float x, z, yaw = m.yaw;
        const bool place = minds::at_place(m.at);
        const Place* p = m.aside && m.place >= 0 && hypotf(n.places[m.place].x - m.x, n.places[m.place].z - m.z) < 2 * M ? &n.places[m.place] : nullptr;
        if (m.look == minds::LookLara && w.person) yaw = atan2f(w.px - m.x, w.pz - m.z);
        else if (m.look == minds::LookAt && will_.where(m.at, x, z)) {
            if (hypotf(x - m.x, z - m.z) > .7f * M) yaw = atan2f(x - m.x, z - m.z);
            else if (place) yaw = n.places[minds::at_number(m.at)].yaw * (2 * kPi / 65536) + kPi;                // before the window, looking in
        } else if (p) yaw = p->yaw * (2 * kPi / 65536);
        m.yaw += clampf(turn_to(m.yaw, yaw), -3.2f * dt, 3.2f * dt);
        return;
    }
    if (m.doing != Walk && m.doing != Hurry && m.doing != Run && m.doing != WaitKerb) { stand(m, me, w, dt); return; }
    const Man* a = m.with >= 0 ? &men_[m.with] : nullptr;
    // lost each other
    if (a && (m.d > m.left + 1.2f * kBlock || m.d < -m.right - 1.2f * kBlock ||
              hypotf(a->x - m.x, a->z - m.z) > 3 * kBlock)) {
        m.with = -1;
        a = nullptr;
        m.nleg = 0;
        m.leg = 1;
    }
    // left alone: his own way from here
    if (m.with < 0 && m.leg > m.nleg) { m.nleg = m.leg = 0; m.last = false; }
    if (nshun_ && !a && !m.off && !m.near_ && !m.goal && m.fear <= 0 && m.over < 0 && !m.crossing && (tick_ + uint32_t(me)) % 6 < uint32_t(m.every)) {
        keep_clear(m, me);
        if (m.halt) return;
    }
    if (!a && !m.off && !m.nleg && !m.last && m.fear <= 0 && m.place >= 0) set_out(m, me, m.place);
    if (m.off && !a && m.fear <= 0) {
        if (off_done(m, me)) { off_stop(m); return; }
        m.last = false;
        const float end = m.back ? m.s : n.ways[m.way].length - m.s;
        if (m.leg >= m.nleg && end < 1.3f * kBlock && !off_next(m) && end < .35f * kBlock) { off_stop(m); return; }      // no further that way
    }
    float stop_aim_s = -1.f;
    if (m.last && !a && m.place >= 0) {
        if (n.places[m.place].kind == BusStop) {
            float qx, qz, qy;
            queue_spot(m.place, int(line_[m.place].size()), qx, qz, qy, w.rain, &stop_aim_s);
            m.back = stop_aim_s < m.s;
        } else {
            m.back = n.places[m.place].s < m.s;
        }
    }

    static const float gait[] = {1, 1.13f, .86f, .84f, 1.10f, 1.04f, 1.07f, .80f, .76f, .82f, .94f};       // city::Manner
    float speed = m.pace * (m.manner < 11 ? gait[m.manner] : 1.f) * (m.extra & Umbrella ? .97f : 1 + .28f * clampf(w.rain * 1.6f, 0.f, 1.f));
    const bool late =
        m.purpose == ToWork && late_[m.id] > .15f || m.purpose == ToSchool && w.hour > 8.6f && w.hour < 10;
    if (late) speed *= 1.22f;
    if (m.mills) speed *= .44f;
    if (m.haste) speed *= m.extra & Old_ ? 1.16f : 1.36f;
    if (m.brisk > 0) speed = m.brisk;
    if (m.fear > 0) speed = (std::max)(speed, (m.extra & Old_ ? 2.2f : 3.6f) * M * (.85f + .3f * chance(m.id, 41)));
    m.doing = m.fear > 0 ? Run : late || m.haste || w.rain > .35f && !(m.extra & Umbrella) ? Hurry : Walk;

    float tx, tz, left, right;
    int to_way = -1, to_leg = 0;                            // where on the route that point is
    float to_s = 0;
    bool to_back = false;
    // ---- where to
    if (a && m.fear <= 0) {
        // Beside the one he goes with, behind him where it is narrow.
        if (a->doing != Walk && a->doing != Hurry && a->doing != Run && a->doing != WaitKerb &&
            hypotf(a->x - m.x, a->z - m.z) < 1.1f * kBlock) {
            m.doing = Talk;
            m.until = 1e6f;
            m.wait = 0;
            return;
        }
        m.way = a->way;
        m.back = a->back;
        m.leg = a->leg;
        m.crossing = a->crossing;
        m.last = a->last;
        m.nleg = 0;
        const Spot q = n.walk(a->way, a->s, 0, left, right);
        const float yaw = q.yaw + (a->back ? kPi : 0.f), fx = sinf(yaw), fz = cosf(yaw);
        const bool abreast = left + right > .42f * kBlock && !a->bold && !a->crossing;
        const bool arm = a->as == city::ActLeads || a->as == city::ActWithChild, bears = a->as == kBears;       // an arm round him: at his right, close by
        // Lara comes towards the two of them: most let go and walk one behind the other for some steps, some hold on.
        const float file = m.by.live && !arm && !bears && abreast ? lets_go(m, *a, w, dt) : 0.f;
        const float side = bears ? 0.f : arm ? (a->as == city::ActLeads ? .48f : .42f) * M : abreast ? m.party * (.31f - .24f * file) * kBlock : m.party * .05f * kBlock,
                    along = bears ? -2.5f * M : arm ? (a->as == city::ActLeads ? 0.f : .1f * M) : abreast ? -.36f * kBlock * file : -.42f * kBlock * fabsf(m.party);
        const float ahead = (std::max)(hypotf(a->vx, a->vz), .3f * M) * .9f;
        tx = a->x - fz * side + fx * (along + ahead);
        tz = a->z + fx * side + fz * (along + ahead);
        m.s = a->s;
        const float d = hypotf(tx - m.x, tz - m.z),
                    v = clampf((d - ahead) * 1.4f + hypotf(a->vx, a->vz), 0.f, speed * 1.5f);
        if (a->doing == WaitKerb && d < ahead + .25f * kBlock) speed = 0; else speed = v;
        if (a->doing == WaitKerb && speed == 0) { m.doing = WaitKerb; m.phase += dt; }
    } else if (m.goal && m.fear <= 0) {
        if (m.at >= 0 && m.at != minds::kBackAt) will_.where(m.at, m.gx, m.gz);
        const float d = hypotf(m.gx - m.x, m.gz - m.z);
        if (d < m.gr) { m.goal = false; m.arrived = m.halt = true; m.doing = Stand; m.ask = 0; m.vx = m.vz = 0; return; }
        tx = m.gx;
        tz = m.gz;
        speed = (std::min)(speed, .45f * M + d * (m.brisk > 2.6f * M ? 3.f : 1.1f));
    } else {
        if (m.fear > 0 && !m.fled) {                        // away from it, whichever end of the way that is
            turn_from(m, m.fx, m.fz);
            m.nleg = m.leg = 0;
            m.last = false;
            m.fled = true;
        } else if (m.fear <= 0 && m.fled) {
            m.fled = m.slips = false;
            m.bold = false;
            if (chance(m.id ^ tick_, 42) < .25f) {
                m.doing = Cower;
                m.until = 4 + 8 * dice_.unit();
                m.nleg = 0;
                m.last = false;
                return;
            }
            set_out(m, me, m.place);
        }
        // A point ahead on the way.
        const float ahead =
            walkbridge::on(n, m.way) ? .52f*M : // JOY wheels
            m.bold ? .45f * kBlock : clampf(.5f * kBlock + hypotf(m.vx, m.vz) * .55f, .7f * kBlock, 1.8f * kBlock);
        uint16_t way = m.way;
        bool back = m.back;
        float s = m.s, rest = m.last ? fabsf((stop_aim_s >= 0.f ? stop_aim_s : n.places[m.place].s) - s) : back ? s : n.ways[way].length - s, go = ahead;
        int leg = m.leg;
        float halt = kNowhere;                               // distance to a kerb he must not leave yet
        while (go > rest && !(m.last && leg >= m.nleg) && leg < m.nleg) {
            const uint16_t q = m.route[leg];
            const Way& e = n.ways[q & 0x7FFF];
            if (e.kind == Over && !m.crossing && e.crossing >= 0) { halt = ahead - go + rest; go = rest; break; }
            go -= rest;
            way = q & 0x7FFF;
            back = (q & 0x8000) != 0;
            ++leg;
            const bool end = leg >= m.nleg && way == n.places[m.place].way;
            rest = end ? (back ? e.length - n.places[m.place].s : n.places[m.place].s) : e.length;
            s = back ? e.length : 0.f;
        }
        const bool ending = !m.off && leg >= m.nleg && way == n.places[(std::max)(int(m.place), 0)].way && m.fear <= 0;
        const float step_ = (std::min)(go, rest);
        s += back ? -step_ : step_;
        float l, r;
        Spot q = n.walk(way, s, 0, l, r);
        // Keep left under pressure too. Sending both frustrated streams to
        // the middle locks a narrow pavement solid behind the bus queue.
        const float taste = n.ways[way].kind == Over || halt < kNowhere || m.over >= 0 || l + r < 1.1f * kBlock
                                ? .35f + .6f * fabsf(m.lane)
                                : m.lane;
        const float mine = m.bold ? (back ? -1.f : 1.f) : back ? -taste : taste;
        const float d = clampf(mine > 0 ? mine * l * .75f : mine * r * .75f, -(std::min)(r, 1.6f * kBlock),
                               (std::min)(l, 1.6f * kBlock));
        q = n.walk(way, s, d, l, r);
        tx = q.x;
        tz = q.z;
        const bool at_line = ending && m.last && lined(n.places[m.place].kind);
        if (ending && (go >= rest - .05f * kBlock || at_line)) {
            const Place& p = n.places[m.place];
            tx = p.x; tz = p.z;
            if (lined(p.kind) || p.kind == Stall || p.kind == Grass || p.kind == Bench) {
                float yaw;
                int rank = 0;
                if (lined(p.kind)) rank = int(line_[m.place].size());
                else while (rank < 7 && side_[m.place] >> rank & 1) ++rank;
                spot(m.place, rank, tx, tz, yaw);
                if (m.visit >= 0 && p.kind == Bench) {
                    tx += sinf(yaw)*.75f*M;
                    tz += cosf(yaw)*.75f*M;
                }
            }
        }
        to_way = way;
        to_leg = leg;
        to_s = s;
        to_back = back;
        if (halt < kNowhere) {
            // The kerb: green, a gap, or somebody who stops.
            const uint16_t t = m.route[leg];
            const Way& e = n.ways[t & 0x7FFF];
            const Crossing& x = n.crossings[e.crossing];
            CrossBoard& b = n.cross[e.crossing];
            const float need = (e.length + .4f * kBlock) / (std::max)(speed, .8f * M);
            // The near half first; the far one when he gets there.
            const int side = t & 0x8000 ? 1 : 0;
            const float near_ = b.come[side], far_side = b.come[1 - side];
            const auto gap = [&](float much) {
                return near_ > (need * .55f + .5f) * much && far_side > (need + .4f) * much;
            };
            bool ok;
            if (m.fear > 0) ok = true;
            else if (m.brisk > 0 && m.near_) ok = m.wait > 1.6f || gap(.6f);               // on duty: a hand up, and over
            else if (x.kind == LightsX) ok = b.relief <= 0 && n.walkers_go(x.joint, need) && near_ > 1.5f ||
                     // this is England
                     m.wait > 2 + 16 * chance(m.id, 47) && b.relief <= 0 && b.held <= 0 && n.lamps[x.joint].quiet > 3 && gap(1.2f);
            else if (x.kind == ZebraX) ok = b.relief <= 0 && gap(.85f);
            else ok = b.relief <= 0 && gap(1.2f - .35f * clampf(m.wait / 25, 0.f, 1.f));
            if (x.kind != LightsX && b.held > (x.kind == ZebraX ? 8.f : 5.f) && b.relief <= -9)
                b.relief = 6 + e.length / (1.15f * M) + .15f * (std::min)(b.held, 80.f);      // until the last of them is over, and one or two cars
            // Look before stepping off the kerb: never step directly into an oncoming car or bicycle
            // that cannot stop, and pause briefly if a stopped vehicle plugs the kerb edge.
            if (ok && m.fear <= 0 && !vehs_.empty() && halt < .9f * kBlock) {
                const Node& far_n = n.nodes[t & 0x8000 ? e.a : e.b];
                float cdx = far_n.x - m.x, cdz = far_n.z - m.z;
                const float clen = (std::max)(hypotf(cdx, cdz), 1.f);
                cdx /= clen; cdz /= clen;
                const int vcx = int(clampf(m.x / kVCell, 0.f, kVCells - 1.f));
                const int vcz = int(clampf(m.z / kVCell, 0.f, kVCells - 1.f));
                const float my = out_[me].now.y;
                for (int vi = (std::max)(vcx - 1, 0); vi <= (std::min)(vcx + 1, kVCells - 1) && ok; ++vi)
                    for (int vj = (std::max)(vcz - 1, 0); vj <= (std::min)(vcz + 1, kVCells - 1) && ok; ++vj)
                        for (int16_t vk = vcell_[size_t(vi) * kVCells + size_t(vj)]; vk >= 0; vk = vnext_[size_t(vk)]) {
                            const VehBox& vb = vehs_[size_t(vk)];
                            if (fabsf(vb.y - my) > 700.f) continue;
                            if (vb.speed > .5f * M) {
                                for (float step_d : {1.2f * M, 2.8f * M}) {
                                    const float sx = m.x + cdx * step_d - vb.x, sz = m.z + cdz * step_d - vb.z;
                                    const float along = sx * vb.sn + sz * vb.cs;
                                    const float s_off = fabsf(sx * vb.cs - sz * vb.sn);
                                    const float stop_d = vb.speed * vb.speed / (2.f * 2.6f * M) + vb.speed * .55f + 2.0f * M;
                                    if (s_off < vb.half + 1.15f * M && along > -vb.rear - .4f * M && along < vb.front + stop_d) {
                                        ok = false;
                                        break;
                                    }
                                }
                            } else if (m.wait < 3.5f) {
                                const float sx = m.x + cdx * 1.1f * M - vb.x, sz = m.z + cdz * 1.1f * M - vb.z;
                                const float along = sx * vb.sn + sz * vb.cs;
                                const float s_off = fabsf(sx * vb.cs - sz * vb.sn);
                                if (s_off < vb.half + .35f * M && along > -vb.rear - .35f * M && along < vb.front + .35f * M) {
                                    ok = false;
                                    break;
                                }
                            }
                        }
            }
            if (ok && halt < .8f * kBlock) m.crossing = true;
            else if (halt < .62f * kBlock || m.doing == WaitKerb ||
                     (hypotf(m.vx, m.vz) < .25f * M && halt < 1.6f * kBlock)) {
                m.doing = WaitKerb;
                m.wait += dt;
                m.phase += dt;
                // 12-second deadlock escape at a non-signalised crossing: try another crossing/route if available
                if (m.wait > 12.f && x.kind != LightsX && !a && !m.goal && !m.off && m.place >= 0 && routes_ < 6) {
                    const uint16_t ow = t & 0x7FFF;
                    const float prev_c = crowd_[ow];
                    crowd_[ow] += 12.f;
                    route(m, m.place);
                    crowd_[ow] = prev_c;
                    if (m.leg < m.nleg && (m.route[m.leg] & 0x7FFF) != ow) {
                        m.doing = Walk;
                        m.wait = 0;
                        return;
                    }
                }
                m.vx *= .5f;
                m.vz *= .5f;
                const Node& far_ = n.nodes[t & 0x8000 ? e.a : e.b];
                m.yaw += clampf(turn_to(m.yaw, atan2f(far_.x - m.x, far_.z - m.z)), -2.5f * dt, 2.5f * dt);
                const float wx_ = m.x + m.vx * dt, wz_ = m.z + m.vz * dt;
                if (!(n.lies(wx_, wz_) & 16)) { m.x = wx_; m.z = wz_; }
                dodge_traffic(m, w, dt);
                return;
            // the drivers see him coming
            } else if (x.kind != LightsX && halt < 1.2f * kBlock)
                b.gather = uint8_t((std::min)(int(b.gather) + 1, 200));
        } else if (n.ways[m.way].kind != Over) m.wait = 0;
        if (ending && m.leg + 1 >= m.nleg && m.place >= 0) {
            const Place& p = n.places[m.place];
            const float e = at_line || go >= rest - .05f * kBlock ? hypotf(tx - m.x, tz - m.z) : hypotf(p.x - m.x, p.z - m.z);
            if (doorway(p.kind) && e < 2 * M) { m.extra &= ~Umbrella; m.folded = 3; }
            const bool parade = p.kind==Bench && (p.pad & 0xffe0)==0xa0a0 && m.visit<0;
            // Reach the shoe mark before blending to the seated clip.
            const bool reached = parade ? go >= rest - .05f*kBlock && e < .21f*M :
                e < (doorway(p.kind) ? .22f : .3f) * kBlock;
            if (reached || e < .8f * kBlock && m.stuck > 2 ||
                (at_line && m.stuck > 3 && hypotf(p.x - m.x, p.z - m.z) < M)) {
                arrive(m, me, w);
                if (p.kind == BusStop && m.seated) {
                    const float qyaw = p.yaw * (2 * kPi / 65536);
                    m.yaw += clampf(turn_to(m.yaw, qyaw), -.48f, .48f);
                }
                return;
            }
            speed = (std::min)(speed, .5f * M + e * 1.3f);
        }
    }
    // Something to look at, somebody to talk to.
    if (!a && !m.goal && !m.trip && !m.off && m.fear <= 0 && m.doing == Walk && n.ways[m.way].kind != Over && m.over < 0 &&
        (tick_ + uint32_t(me) * 7) % 24 < uint32_t(m.every)) {
        for (const Sight& s : sights_) {
            const float d = hypotf(s.x - m.x, s.z - m.z);
            if (d > 19 * kBlock || m.stared || chance(m.id ^ uint32_t(s.x), 43) > .62f) continue;
            if (d < (4 + 9 * chance(m.id, 44)) * kBlock || dice_.unit() < .12f) {
                m.doing = Gape;
                m.until = (std::min)(s.left, 5 + 16 * dice_.unit());
                m.fx = s.x;
                m.fz = s.z;
                m.stared = true;
                m.vx = m.vz = 0;
                return;
            }
        }
        if (!will_.move && dice_.unit() < .02f && !late && m.chat <= 0) {
            const int cx = int(m.x / kCell), cz = int(m.z / kCell);
            for (int32_t k = cell_[size_t(clampf(float(cx), 0, kCells - 1.f)) * kCells +
                                   size_t(clampf(float(cz), 0, kCells - 1.f))];
                 k >= 0; k = next_[k]) {
                Man& o = men_[k];
                if (k == me || o.doing != Walk || o.with >= 0 || o.chat > 0 || o.vx * m.vx + o.vz * m.vz >= 0 ||
                    n.ways[o.way].kind == Over || o.over >= 0 || hypotf(o.x - m.x, o.z - m.z) > 1.6f * M)
                    continue;
                m.doing = o.doing = Talk;                    // they know each other
                m.until = o.until = 6 + 22 * dice_.unit();
                m.chat = o.chat = 90;
                m.fx = o.x; m.fz = o.z; o.fx = m.x; o.fz = m.z;
                m.vx = m.vz = o.vx = o.vz = 0;
                return;
            }
        }
    }
    // ---- the step
    const Spot q = n.walk(m.way, m.s, 0, left, right);
    const float hx = sinf(q.yaw), hz = cosf(q.yaw), nx = -hz, nz = hx;       // left of the way seen from its node a
    float d = (m.x - q.x) * nx + (m.z - q.z) * nz;
    const float dx = tx - m.x, dz = tz - m.z, far_ = (std::max)(hypotf(dx, dz), 1.f);
    if (injury) speed *= injury(m.id);
    const float v = (std::min)(speed, far_ * 3.f);
    // A car or a mad woman comes right at him.
    bool leap = false;
    if (w.person && !minds_her(w) && w.pvx * w.pvx + w.pvz * w.pvz > 3 * M * 3 * M) {
        const float rx = m.x - w.px, rz = m.z - w.pz, sp = hypotf(w.pvx, w.pvz), ux = w.pvx / sp, uz = w.pvz / sp,
                    on = rx * ux + rz * uz, off = rx * uz - rz * ux;
        if (on > 0 && on < sp * 1.3f + w.plen && fabsf(off) < w.phalf + .8f * M) {
            leap = true;
            m.leapt = w.phalf > .5f * M;
            const float side = off > 0 ? 1.f : -1.f;
            m.vx += (uz * side * 4.5f * M - m.vx) * (std::min)(1.f, dt * 7);
            m.vz += (-ux * side * 4.5f * M - m.vz) * (std::min)(1.f, dt * 7);
            m.doing = Run;
            m.mood = Scared;
            if (on < w.plen + kRadius && fabsf(off) < w.phalf + .5f * kRadius && !m.struck) {
                ++stats_.hit;
                m.struck = true;
            }
        }
    }
    if (!leap) {
        const bool final_ = (m.last && m.leg >= m.nleg && far_ < 1.4f * kBlock && !a) || (m.goal && m.near_);
        float aside = 0, aim_x = dx, aim_z = dz;
        if (m.stuck > 2 && (!final_ || m.stuck > 5) && !m.crossing && !a && m.fear <= 0) {
            // If keeping left did not get him through, take turns
            // yielding into the other side. Never back into traffic.
            const bool yield = m.stuck > 5 && ((tick_/76 + m.id) & 1);
            const float side = m.back != yield ? -1.f : 1.f;
            const float past = (std::min)(.75f * M, (side > 0 ? left : right) + .12f * M);
            if (!(n.lies(q.x + nx * past * side, q.z + nz * past * side) & (8 | 16))) {
                aside = clampf((past * side - d) * 2, -.8f * M, .8f * M);
                if (yield && fabsf(aside) > .3f*M) {
                    aim_x = (m.back ? hx : -hx)*far_*.24f;
                    aim_z = (m.back ? hz : -hz)*far_*.24f;
                }
            }
        }
        steer(m, me, w, dt, aim_x / far_ * v + nx * aside, aim_z / far_ * v + nz * aside, (std::max)(v * 1.15f, .4f * M), !final_ && !m.bold, left,
              right, nx, nz, d);
    }
    m.x += m.vx * dt;
    m.z += m.vz * dt;
    for (int i = 0; i < w.nboxes; ++i) {
        const auto& b = w.boxes[i];
        const float rx = m.x - b.x, rz = m.z - b.z;
        if (rx * rx + rz * rz > 4.5f * M * 4.5f * M) continue;
        const float f = rx * b.fx + rz * b.fz, s = rx * b.fz - rz * b.fx;
        const float along = b.hd + kRadius + .08f * M - fabsf(f), across = b.hw + kRadius + .08f * M - fabsf(s);
        if (along > 0 && across > 0) {
            if (along < across) { const float p_ = copysignf(along, f); m.x += p_ * b.fx; m.z += p_ * b.fz; }
            else { const float p_ = copysignf(across, s); m.x += p_ * b.fz; m.z -= p_ * b.fx; }
        }
    }
    dodge_traffic(m, w, dt);
    // Back onto the way: how far along, and not over its edge.
    d = (m.x - q.x) * nx + (m.z - q.z) * nz;
    const bool home = m.last && m.leg >= m.nleg && !a && far_ < 1.6f * kBlock;
    const float over = d > left ? d - left : d < -right ? d + right : 0.f;
    if (walkbridge::on(n, m.way)) { // JOY wheels. Stay between the two rails even at a dogleg.
        const float pull = clampf(d - clampf(d, -.60f*M, .60f*M), -2*M*dt, 2*M*dt);
        m.x -= pull*nx; m.z -= pull*nz;
    } else if (m.goal && m.near_ && over != 0 && n.lies(m.x, m.z) & 16) { m.x -= m.vx * dt; m.z -= m.vz * dt; }       // up to it across the square, not through a house
    else if (over != 0 && !home && !m.bold && !(m.goal && m.near_)) {
        const float push = clampf(over, -2.2f * M * dt, 2.2f * M * dt);
        const float tx_ = m.x - nx * push, tz_ = m.z - nz * push;
        if (clear_of_vehs(tx_, out_[me].now.y, tz_, .18f * M)) {
            m.x = tx_;
            m.z = tz_;
            d -= push;
        }
    }
    m.left = left;
    m.right = right;
    space(m, me, w, dt);
    dodge_traffic(m, w, dt);
    m.s += (m.x - q.x) * hx + (m.z - q.z) * hz;
    m.d = d = (m.x - q.x) * nx + (m.z - q.z) * nz;
    m.vx = (m.x - m.ox) / dt;
    m.vz = (m.z - m.oz) / dt;
    // A way that doubles back on itself: he is at the point he was heading for, whatever the measuring rod says.
    if (!a && to_way >= 0 && far_ < .16f * kBlock && !(m.last && m.leg >= m.nleg) && m.fear <= 0 && m.leg <= m.nleg) {
        if (n.ways[m.way].kind == Over && to_way != m.way) m.crossing = false;
        m.way = uint16_t(to_way);
        m.leg = uint8_t(to_leg);
        m.back = to_back;
        m.s = to_s;
        m.last = m.leg >= m.nleg && m.place >= 0 && m.way == n.places[m.place].way;
    } else if (m.goal) m.s = clampf(m.s, 0.f, n.ways[m.way].length);
    else if (!a) {
        const float length = n.ways[m.way].length;
        const float past = m.back ? -m.s : m.s - length;
        const float near_end = m.back ? m.s : length - m.s;
        const uint16_t node = m.back ? n.ways[m.way].a : n.ways[m.way].b;
        // Round a corner on the inside he never reaches the node itself.
        if (past >= 0 || near_end < .16f * kBlock + .8f * fabsf(d)) {
            const bool was_over = n.ways[m.way].kind == Over;
            if (m.leg < m.nleg) {
                const uint16_t t = m.route[m.leg];
                if (n.ways[t & 0x7FFF].kind == Over && !m.crossing) m.s = m.back ? 0.f : length;     // not yet
                else {
                    ++m.leg;
                    m.way = t & 0x7FFF;
                    m.back = (t & 0x8000) != 0;
                    const Way& e = n.ways[m.way];
                    // Where he is beside the new way, not merely at its beginning.
                    float l, r;
                    const Spot b0 = n.walk(m.way, m.back ? e.length : 0.f, 0, l, r);
                    const float on = clampf((m.x - b0.x) * sinf(b0.yaw) + (m.z - b0.z) * cosf(b0.yaw),
                                            m.back ? -e.length : 0.f, m.back ? 0.f : e.length);
                    m.s = clampf((m.back ? e.length : 0.f) + on, 0.f, e.length);
                    m.last = m.leg >= m.nleg && m.place >= 0 && m.way == n.places[m.place].way;
                    if (was_over) { m.crossing = false; m.wait = 0; }
                    // the route was longer than he can remember
                    if (m.off) m.last = false;
                    else if (m.leg >= m.nleg && !m.last && m.fear <= 0) set_out(m, me, m.place);
                }
            } else if (m.fear > 0) {
                float best = -1e30f;
                int pick_ = -1;
                const Node& k = n.nodes[node];
                for (int i = 0; i < k.count; ++i) {
                    const uint16_t t = n.node_ways[k.first + i];
                    const Way& e = n.ways[t];
                    if (t == m.way || e.kind == Doorway) continue;
                    const Node& o = n.nodes[e.a == node ? e.b : e.a];
                    const float gain = (hypotf(o.x - m.fx, o.z - m.fz) - hypotf(k.x - m.fx, k.z - m.fz)) /
                                           (std::max)(e.length, kBlock) -
                                       (e.kind == Over ? .7f : 0.f) + .4f * dice_.unit();
                    if (gain > best) { best = gain; pick_ = t; }
                }
                if (pick_ >= 0 && best > -.6f) {
                    m.back = n.ways[pick_].b == node;
                    m.way = uint16_t(pick_);
                    m.s = m.back ? n.ways[pick_].length : 0.f;
                    m.crossing = n.ways[pick_].kind == Over;
                } else if (hypotf(m.x - m.fx, m.z - m.fz) < 11 * M && escape(m, 15 * M)) m.s = clampf(m.s, 0.f, length);
                else {                                      // no way out: down behind the nearest thing
                    m.fear = 0;
                    m.fled = m.last = false;
                    m.nleg = m.leg = 0;
                    m.s = clampf(m.s, 0.f, length);
                    m.doing = Cower;
                    m.until = 6 + 10 * dice_.unit();
                }
            } else if (m.off) { m.s = clampf(m.s, 0.f, length); if (!off_next(m)) { off_stop(m); return; } }
            else if (!m.last) { m.s = clampf(m.s, 0.f, length); set_out(m, me, m.place); }
        }
        m.s = clampf(m.s, 0.f, n.ways[m.way].length);
    }
    if (!m.last && m.fear <= 0 && !a && !m.bold && !m.goal) {
        float l, r;
        const Spot at = n.walk(m.way, m.s, 0, l, r);
        if (hypotf(at.x - m.x, at.z - m.z) > (std::max)(l, r) + 1.6f * kBlock) {
            ++stats_.lost;
            m.bold = true;
            m.stuck = 7;
            lost_ = int(m.id);
        }
    }
    // Feet and face.
    const float sp = hypotf(m.vx, m.vz);
    const float went = sp * dt;
    // BRAWL. A sidestep keeps the opponent in view.
    if (m.goal && m.look==minds::LookLara && m.at>=(minds::kDutyAt|brawl::mark) &&
        m.at<(minds::kDutyAt|brawl::mark)+24 && hypotf(m.x-w.px,m.z-w.pz)<1.85f*M)
        m.yaw+=clampf(turn_to(m.yaw,atan2f(w.px-m.x,w.pz-m.z)),-6.f*dt,6.f*dt);
    else face_path(m, me, tick_, dt, dx, dz); // JOY wheels
    m.phase += went / (m.doing == Run ? 2.3f * M : (.55f + .62f * sp / M) * M);        // a stride is two steps
    if (m.phase > 4096) m.phase -= 4096;
    if (went < .18f * M * dt + 1 && speed > .4f * M) m.stuck += dt;
    else m.stuck = (std::max)(0.f, (std::min)(m.stuck, 9.f) - dt * 2);
    // No further after some seconds than a few steps: try the free
    // side, then price the obstruction into a fresh route from here.
    m.push = (std::max)(0.f, m.push - dt);
    m.swept = !leap && !a && speed > .4f * M && m.vx * dx + m.vz * dz < 0 ? m.swept + dt : 0.f;
    if (m.swept > 1) m.push = 2.5f;
    if ((m.since += dt) > 7) {
        if (hypotf(m.x - m.ax, m.z - m.az) < 1.8f * M && speed > .4f * M && !m.crossing) {
            m.push = 5;
            if (m.visit >= 0 && m.last && hypotf(m.x-n.places[m.place].x, m.z-n.places[m.place].z) < 3*M) {
                // The shop window can be seen from behind the front row.
                arrive(m, me, w);
                return;
            }
            if (!a && !m.goal && !m.off && m.fear <= 0 && m.place >= 0 && m.leg < m.nleg && routes_ < 6) {
                const int blocked = m.route[m.leg] & 0x7fff;
                const float cost = crowd_[blocked];
                crowd_[blocked] += 4;
                route(m, m.place);
                crowd_[blocked] = cost;
            }
        }
        m.ax = m.x;
        m.az = m.z;
        m.since = 0;
    }
    if (m.stuck > 3 && !m.bold && !a) {
        if (m.stuck <= 3 + dt) m.lane = m.lane < 0 ? .72f : -.72f;
        if (m.stuck > 6) m.bold = true;
    } else if (m.push > 0) m.bold = true;
    else if (m.bold && m.fear <= 0 && m.stuck <= 0) m.bold = false;
}

// A last check after acceleration and the correction at a pavement edge.
// Slide along the shoulder in front of him. A queue, and people who turn
// to speak, have to leave room just as the two streams of walkers do.
void Walkers::space(Man& m, int me, const Scene& w, float dt) {
    const int cx = int(m.ox / kCell), cz = int(m.oz / kCell);
    const bool walking = m.doing == Walk || m.doing == Run || m.doing == Hurry;
    // A change of direction from the kerb is not extra momentum.
    const float limit = walking ? clampf(hypotf(m.vx, m.vz), .85f * M, m.gait()) * dt : .8f * M * dt; // JOY folk
    // Recheck the closest neighbours after the last slide. Another
    // shoulder, or a fixed wall, can undo the first correction.
    int close[12], count = 0;
    for (int i = (std::max)(cx - 1, 0); i <= (std::min)(cx + 1, kCells - 1); ++i)
        for (int j = (std::max)(cz - 1, 0); j <= (std::min)(cz + 1, kCells - 1); ++j)
            for (int k = cell_[size_t(i) * kCells + j]; k >= 0; k = next_[k]) {
                if (k == me) continue;
                const Man& o = men_[k];
                if (o.doing == Away || o.hid) continue;
                float dx = m.x - o.x, dz = m.z - o.z;
                if (fabsf(dx) > 1.15f * M || fabsf(dz) > 1.15f * M) continue;
                if (walkbridge::apart(*net_, m.way, out_[me].now.y, o.way, out_[k].now.y)) continue; // JOY wheels
                const float d2 = dx * dx + dz * dz;
                if (d2 < .65f*M*.65f*M && count < 12) close[count++] = k;
                const bool pair = (m.extra & o.extra & Umbrella) != 0;
                if ((pair && d2 < 1.12f * M * 1.12f * M) ||
                    ((m.extra | o.extra) & Umbrella && d2 < .78f * M * .78f * M)) {
                    const bool mine = pair ? m.id > o.id : (m.extra & Umbrella) != 0;
                    Man& lower = mine ? m : men_[k];
                    lower.folded = 3;
                    lower.extra &= ~Umbrella;
                    if (!mine) out_[k].extra &= ~Umbrella;
                }
                const float gap = (m.doing == Lie || o.doing == Lie ? 1.08f : o.doing == Sit ? .74f : m.doing == Talk && o.doing == Talk ? .76f :
                                   (m.extra | o.extra) & Child ? .41f : .47f) * M;
                if (d2 < gap * gap) {
                    float d = sqrtf(d2);
                    if (d < 1) { dx = m.id < o.id ? 1.f : -1.f; dz = 0; d = 1; }
                    const float push = (std::min)(gap - d, limit) / d;
                    m.x += dx * push; m.z += dz * push;
                }
                const bool o_pram = o.as == city::ActPram || o.act == city::ActPram;
                const bool o_trol = o.as == city::ActTrolley || o.act == city::ActTrolley;
                if (o_pram || o_trol) {
                    const float off = (o_pram ? .62f : .75f) * M;
                    const float sn = sinf(o.yaw), cs = cosf(o.yaw);
                    const float px_ = o.x + sn * off, pz_ = o.z + cs * off;
                    const float pdx = m.x - px_, pdz = m.z - pz_;
                    const float along = pdx * sn + pdz * cs, side = pdx * cs - pdz * sn;
                    const float hl = (o_pram ? .425f : .45f) * M + .20f * M;
                    const float hw = (o_pram ? .275f : .29f) * M + .20f * M;
                    if (fabsf(along) < hl && fabsf(side) < hw) {
                        const float el = hl - fabsf(along), es = hw - fabsf(side);
                        if (es <= el) {
                            const float sg = side >= 0.f ? 1.f : -1.f;
                            const float p_ = (std::min)(es, limit);
                            m.x += cs * sg * p_; m.z -= sn * sg * p_;
                        } else {
                            const float sg = along >= 0.f ? 1.f : -1.f;
                            const float p_ = (std::min)(el, limit);
                            m.x += sn * sg * p_; m.z += cs * sg * p_;
                        }
                    }
                }
            }
    float dx = m.x - m.ox, dz = m.z - m.oz, d = hypotf(dx, dz);
    if (d > limit) { dx *= limit / d; dz *= limit / d; d = limit; m.x = m.ox + dx; m.z = m.oz + dz; }
    const auto clear = [&](float x, float z) {
        for (int i = 0; i < count; ++i) {
            const Man& o = men_[close[i]];
            const float a = o.x-x, b = o.z-z, u = o.x-m.ox, v = o.z-m.oz;
            const float gap = (o.doing == Sit ? .6f : .39f)*M;
            if (a*a+b*b < (std::min)(gap*gap, u*u+v*v)) return false;
        }
        return true;
    };
    if (count && !clear(m.x, m.z)) { m.x = m.ox; m.z = m.oz; return; }
    m.skirt = (std::max)(0.f, m.skirt - dt);
    if (d < .1f || !w.obstacle || fabsf(m.x - w.x) > 30 * kBlock || fabsf(m.z - w.z) > 30 * kBlock) return;      // seventy metres off nobody sees a post brushed
    // Look past the next footfall. A post on a bend can be quite invisible
    // to the pavement widths. Pick one side and keep it until past the post.
    const float y = out_[me].now.y + 171, ahead = 1 + ((m.extra & Bag) ? 95 : 62) / d; // JOY wheels. Plus the swept radius.
    float nx, nz;
    // One long look instead of one for every step while he keeps his line.
    const float ux = dx / d, uz = dz / d, reach = d * ahead;
    if (m.clear >= reach && ux * m.clx + uz * m.clz > .9994f) { m.clear -= d; return; }
    const float farther = reach + 1.05f * M; // JOY wheels. Reuse the clear part of a longer sweep.
    m.clx = ux; m.clz = uz;
    if (!w.obstacle(m.ox, y, m.oz, ux * farther, 0, uz * farther, nx, nz)) { m.clear = farther - d; return; }
    m.clear = 0;
    if (!w.obstacle(m.ox, y, m.oz, dx * ahead, 0, dz * ahead, nx, nz)) return;
    if (m.skirt == 0) m.turn = dx * nz - dz * nx >= 0 ? 1.f : -1.f;
    m.skirt = .65f;
    m.x = m.ox; m.z = m.oz;
    if (!walking) return;
    for (int s = 0; s < 2; ++s) {
        const float x = d * (m.turn * nz * .95f + .24f * nx), z = d * (-m.turn * nx * .95f + .24f * nz);
        float a, b;
        if (!m.crossing && m.over < 0 && !(net_->lies(m.ox, m.oz) & 8) && // JOY wheels
            (net_->lies(m.ox + x, m.oz + z) & 8)) { m.turn = -m.turn; continue; }
        if (clear(m.ox+x, m.oz+z) && !w.obstacle(m.ox, y, m.oz, x * ahead, 0, z * ahead, a, b)) {
            m.x += x; m.z += z;
            break;
        }
        m.turn = -m.turn;
    }
}

// ------------------------------------------------------------------------------------------------ all of them
void Walkers::add_to_grid(int me) {
    const Man& m = men_[me];
    const int c = int(clampf(m.x / kCell, 0, kCells - 1.f)) * kCells + int(clampf(m.z / kCell, 0, kCells - 1.f));
    if (cell_[c] < 0) cell_used_.push_back(c);
    next_[me] = cell_[c];
    cell_[c] = me;
}
bool Walkers::vacant(const Man& m, int first, const int* party, int count) const {
    const auto blocks = [&](const Man& o) {
        const float dx = o.x - m.x, dz = o.z - m.z;
        const float gap = (o.doing == Lie || m.doing == Lie ? 1.12f : o.doing == Sit || m.doing == Sit ? .68f : .55f) * M;
        return dx * dx + dz * dz < gap * gap;
    };
    // A party only enters the index once every member has a clear spot.
    for (int i = 0; i < count; ++i) if (party[i] >= 0 && blocks(men_[party[i]])) return false;
    const int cx = int(m.x / kCell), cz = int(m.z / kCell);
    for (int i = (std::max)(cx - 1, 0); i <= (std::min)(cx + 1, kCells - 1); ++i)
        for (int j = (std::max)(cz - 1, 0); j <= (std::min)(cz + 1, kCells - 1); ++j)
            for (int k = cell_[i * kCells + j]; k >= 0; k = next_[k])
                if (k != first && men_[k].doing != Away && blocks(men_[k])) return false;
    return true;
}
void Walkers::grid() {
    for (int32_t c : cell_used_) cell_[c] = -1;
    cell_used_.clear();
    for (int i = 0; i < size(); ++i)
        if (men_[i].doing != Away && !men_[i].hid) add_to_grid(i);
}
// A window attracts browsers, a clocking-on shift brings people to work,
// and fine weather brings day trippers out to the rides and the sea.
void Walkers::invitations(const Scene& w) {
    next_outing_ = 0;
    centre_x_ = w.x;
    centre_z_ = w.z;
    outings_.clear();
    // Market days (Wednesday, Friday, Saturday: city_market_plan.h) fill the square; on the others the shops by it have a third of that.
    const bool market = w.day == 3 || w.day == 5 || w.day == 6;
    // After the shops: the pubs, busier at the end of the week and in summer, until closing time.
    if (book_ && !w.snow && w.rain < .27f && w.hour > 18.5f && w.hour < 22.9f) {
        const uint32_t seed = uint32_t(w.plan+1)*113 + uint32_t(w.hour*2);
        for (unsigned i = 0; i < net_->places.n && outings_.size() < size_t(set_.most)*2; ++i) {
            const Place& p = net_->places[i];
            if (p.kind != Pub || nearby_[i].empty() || hypotf(p.x-w.x, p.z-w.z) > 80*M) continue;
            const int demand = (w.summer ? 4 : 2) + (w.day == 5 || w.day == 6 ? 2 : 0);
            for (int j = visiting_[i]; j < demand; ++j)
                outings_.push_back({nearby_[i][draw(i ^ seed, j+1) % nearby_[i].size()], uint16_t(i), ToPub, 1});
        }
        return;
    }
    if (!book_ || w.snow || w.rain > .27f || w.hour < 7 || w.hour > 18.5f || (!w.day && w.hour < 11)) return;
    const bool day = w.hour >= 9.75f && w.hour <= 17.05f;
    const bool shift = w.day > 0 && w.day < 6;
    const bool lunch = w.hour >= 11.8f && w.hour < 14.15f;
    const bool commuting = w.hour < 9.6f || w.hour >= 16.6f;
    const uint32_t seed = uint32_t(w.plan+1)*113 + uint32_t(w.hour*2);
    for (int band = 0; band < 2; ++band) {
        for (unsigned i = 0; i < net_->places.n && outings_.size() < size_t(set_.most)*2; ++i) {
            const Place& p = net_->places[i];
            const auto& near = nearby_[i];
            if (near.empty()) continue;
            const float d = hypotf(p.x-w.x, p.z-w.z);
            if (d > 106*M || (d > 41*M) != (band != 0)) continue;
            const int r = front::role(p);
            int demand = 0;
            uint8_t why = ToSee, trade = 1;
            const bool docks = p.zone == Docklands || p.zone == Port;
            if (day && (r == front::Shore || r == front::Rail || r == front::Gate || r == front::Games ||
                        r == front::Wheel || r == front::Terrace || r == front::Shelter)) {
                demand = w.summer ? (r == front::Games || r == front::Shelter ? 3 : 4) : 1;
            } else if (shift && docks && (r == front::Dock || p.kind == Quay || p.kind == Office || p.kind == Works)) {
                demand = r == front::Dock ? 4 : p.kind == Office ? 7 : lunch ? 4 : 3;
                why = ToWork; trade = 2;
            } else if (r == front::Station || p.kind == Station || (p.kind == BusStop && p.zone == StationQ)) {
                demand = commuting ? 11 : day ? 7 : 2;
                why = ToStation;
            } else if (shift && p.kind == Office && (commuting || lunch)) {
                demand = commuting ? 10 : 7;
                why = lunch ? ToLunch : ToWork;
            } else if (shift && commuting && w.hour < 10 && (p.kind == Shop || p.kind == Stall || p.kind == Cafe)) {
                demand = p.kind == Stall ? 1 : 2;
                why = ToWork;
            } else if (day && (p.kind == Shop || r == front::High || r == front::Square || p.kind == Stall)) {
                demand = p.kind == Stall ? 2 : r == front::High ? 7 : 4;
                why = p.kind == Stall ? ToMarket : ToShop;
            } else if (day && (p.kind == Cafe || p.kind == Pub)) {
                demand = lunch ? 5 : 1;
                why = ToLunch;
            } else if (day && (p.kind == Quay || p.kind == Bench || p.kind == News)) {
                demand = p.kind == Quay ? 3 : p.zone == Terrace ? 4 : 2;
                why = ToRest;
            }
            if (w.hour > 17 && !(commuting && shift && (p.kind == Office || p.kind == Station))) demand /= 3;
            if (by_market_[i] && !market && (p.kind == Shop || p.kind == Stall || p.kind == Cafe || r == front::High || r == front::Square)) demand = (demand + 1) / 3;
            else if (p.kind == Stall && demand > 1) demand = 1;          // and somebody of his own day comes as well: one or two at each half of a stall
            if (d > 56*M && !commuting && p.zone != Terrace) demand = (demand+1)/2;
            for (int j = visiting_[i]; j < demand && outings_.size() < size_t(set_.most)*2; ++j) {
                const auto from = near[draw(i ^ seed, j+1) % near.size()];
                outings_.push_back({from, uint16_t(i), why, trade});
            }
        }
    }
}
void Walkers::invite(const Scene& w, unsigned count) {
    // Use unaccompanied adults with time at home before their next line.
    // Never take a child, an indoor worker or somebody needed by a party.
    for (unsigned tries = 0; count && tries < 12*count + 60 && next_outing_ < outings_.size() &&
         !spare_.empty() && (!deadline_ || micros() < deadline_); ++tries) {
        const uint32_t c = draw(guest_++, unsigned(w.plan)+27) % citizens_;
        if (slot_[c] >= 0 || kept_[c] || int64_t(c) == followed_ || late_[c] > 0 || (book_->extra(c) & Child)) continue;
        Line l[kDay];
        const int n = written(c, l, kDay);
        if (!n) continue;
        int k = n-1;
        while (k > 0 && l[k].from > w.hour) --k;
        if (l[k].lead >= 0 || l[k].many || l[k].place != book_->home(c) ||
            (k && l[k].from + .5f > w.hour) || (k+1 < n && l[k+1].from < w.hour+.5f)) continue;
        const unsigned at = next_outing_++;
        wake(w,c,deadline_ != 0,int(at));
        --count;
    }
}
void Walkers::populate(const Scene& w) {
    const int64_t start = micros();
    const int opening = int(w.hour * 4) + 128*w.day + (w.rain > .27f || w.snow ? 1024 : 0);
    const bool jump = tick_ == 1 || hypotf(w.x - at_x_, w.z - at_z_) > 12 * kBlock;
    at_x_ = w.x;
    at_z_ = w.z;
    if (jump) {
        fill_ = 30;
        cursor_ = 0;
        reach_ = set_.reach;
        for (int i = 0; i < size(); ++i)
            if (men_[i].doing != Away && int64_t(men_[i].id) != followed_ &&
                ((men_[i].visit >= 0 && opening != opening_) ||
                 hypotf(men_[i].x - w.x, men_[i].z - w.z) > 60 * kBlock)) remove(i);
    }
    grid();
    if (jump || tick_ % 8 == 1) {
        milling_ = around_ = square_ = 0;
        for (const Man& m : men_) if (m.doing != Away) {
            milling_ += m.mills || (m.with >= 0 && men_[size_t(m.with)].mills) ||
                        (m.visit >= 0 && m.doing == Stand && net_->places[m.visit].kind == Stall);
            around_ += hypotf(m.x - w.x, m.z - w.z) < 15 * M;
            square_ += m.place >= 0 && net_->places[m.place].kind == Stall;
        }
    }
    // Spend the covered part of the fade on the new neighbourhood. Afterwards
    // only doors, arriving buses and places out of sight can admit anyone.
    placing_ = true;
    const bool filling = fill_ > 3;
    if (filling) {
        deadline_ = start + 1680;
    } else {
        const int left = int(spare_.size());
        if (left < set_.most / 40) reach_ = (std::max)(reach_ - .25f * kBlock, 20 * kBlock);
        else if (left > set_.most / 12) reach_ = (std::min)(reach_ + .1f * kBlock, set_.reach);
    }
    if (jump || opening_ != opening || hypotf(w.x-centre_x_, w.z-centre_z_) > 25*M) {
        opening_ = opening;
        invitations(w);
    }
    if (filling || routes_ < 4) invite(w, filling ? 44u : 1u);
    const uint32_t many = filling ? (citizens_ + 10) / 11 : (std::max)(1u, citizens_ / 120);
    for (uint32_t i = 0; i < many; ++i) {
        if (cursor_ >= citizens_) { cursor_ = 0; abroad_ = stats_.abroad; stats_.abroad = 0; }
        if (spare_.empty() || (deadline_ && micros() >= deadline_)) break;
        const uint32_t c = cursor_++;
        wake(w, c, filling);
        if (cursor_ == c) break;
    }
    placing_ = false;
    deadline_ = 0;
    stats_.populate_us = int(micros() - start);
    if (filling) return;
    if (followed_ >= 0 && followed_ < int64_t(citizens_) && tick_ % 8 == 0)
        wake(w, book_ ? uint32_t(followed_) : uint32_t(lead(uint32_t(followed_))), false);
    for (size_t i = tick_ % 8; i < men_.size(); i += 8) {
        const Man& m = men_[i];
        if (m.doing == Away || int64_t(m.id) == followed_) continue;
        const float d = hypotf(m.x - w.x, m.z - w.z);
        if (d > (kept_[m.id] ? set_.reach * 1.6f : reach_ * 1.1f) && hidden(w, m.x, m.z, 30 * M)) remove(int(i));             // kept: he is out on duty, and she waits for him
    }
}
// A conversation belongs to a stopped party, or to neighbours on the
// same errand. Leave scripted exchanges, seats and doors alone.
void Walkers::conversations(const Scene& w) {
    for (Walker& o : out_) o.speaker = o.facing = -1;
    const auto ready = [&](int k) {
        const Man& m = men_[k];
        return (m.doing == Talk || (m.doing == Stand && m.until > 1)) && !m.halt && !m.hid &&
               !m.seated && !m.crossing && m.over < 0 && m.fear <= 0 && m.act == minds::kActNone &&
               net_->ways[m.way].kind != Doorway && !(net_->lies(m.x,m.z) & 24);
    };
    for (int i = 0; i < size(); ++i) {
        const Man& a = men_[i];
        if (out_[i].speaker >= 0 || (a.doing != Talk && a.visit < 0) || !ready(i)) continue;
        int group[5] = {i}, n = 1;
        float x = a.x, z = a.z;
        const int cx = int(a.x/kCell), cz = int(a.z/kCell);
        for (int u = (std::max)(0,cx-1); u <= (std::min)(cx+1,kCells-1); ++u)
            for (int v = (std::max)(0,cz-1); v <= (std::min)(cz+1,kCells-1); ++v)
                for (int k = cell_[u*kCells+v]; k >= 0 && n < 5; k = next_[k]) {
                    const Man& b = men_[k];
                    if (k == i || out_[k].speaker >= 0 || !ready(k)) continue;
                    const bool party = a.with == k || b.with == i || (a.with >= 0 && b.with == a.with);
                    if (!party && !(a.doing == Talk && b.doing == Talk) &&
                        !(a.visit >= 0 && b.visit >= 0 && a.purpose == b.purpose)) continue;
                    if (hypotf(a.x-b.x,a.z-b.z) > 1.95f*M) continue;
                    group[n++] = k;
                    x += b.x; z += b.z;
                }
        if (n < 2) continue;
        x /= n; z /= n;
        if (net_->lies(x,z) & 24) continue;
        // Keep their cyclic order when a third friend joins the pair.
        const auto angle = [&](int k) { return atan2f(men_[k].x-x,men_[k].z-z); };
        const float start = angle(i);
        const auto offset = [&](int k) { const float d = angle(k)-start; return d < 0 ? d+2*kPi : d; };
        std::sort(group+1,group+n,[&](int l,int r){return offset(l)<offset(r);});
        const int turn = int((tick_/99 + a.id) % n);
        const float radius = (.52f+.1f*(n-2))*M;
        for (int j = 0; j < n; ++j) {
            const int k = group[j];
            Walker& o = out_[k];
            Man& m = men_[k];
            o.speaker = int16_t(group[turn]);
            o.facing = int16_t(group[j == turn ? (turn+1)%n : turn]);
            const float phi = start + (2*kPi/n)*j, tx = x+radius*sinf(phi), tz = z+radius*cosf(phi);
            const bool ok = !(net_->lies(tx,tz) & 24) && (!w.free || w.free(tx,o.now.y,tz));
            m.ring_x = ok ? tx : m.x;
            m.ring_z = ok ? tz : m.z;
        }
    }
}
void Walkers::divert(int slot, const Walker& pose) {
    if (slot < 0 || slot >= size() || out_[slot].id != pose.id || out_[slot].doing == Away) return;
    out_[slot] = pose;
    auto& m = men_[slot];
    m.x = m.ox = pose.now.x;
    m.z = m.oz = pose.now.z;
    m.yaw = m.oyaw = pose.now.yaw;
    m.vx = m.vz = 0; m.every = 1;
}
void Walkers::build_vehs(const Scene& w) {
    for (int16_t c : vcell_used_) vcell_[size_t(c)] = -1;
    vcell_used_.clear();
    vehs_.clear();
    vnext_.clear();
    const float lim = reach_ + 24.f * M;
    const auto add = [&](const VehBox& b) {
        if (vehs_.size() >= 1024) return;
        const int16_t idx = int16_t(vehs_.size());
        vehs_.push_back(b);
        const int cx = int(clampf(b.x / kVCell, 0.f, kVCells - 1.f));
        const int cz = int(clampf(b.z / kVCell, 0.f, kVCells - 1.f));
        const int16_t cell = int16_t(cx * kVCells + cz);
        if (vcell_[size_t(cell)] < 0) vcell_used_.push_back(cell);
        vnext_.push_back(vcell_[size_t(cell)]);
        vcell_[size_t(cell)] = idx;
    };
    if (traffic_) {
        const int nv = traffic_->size();
        for (int i = 0; i < nv; ++i) {
            const traffic::Vehicle& v = (*traffic_)[i];
            if (v.doing == traffic::Nothing) continue;
            if (fabsf(v.now.x - w.x) > lim || fabsf(v.now.z - w.z) > lim) continue;
            const traffic::Shape& s = traffic::shape(v.kind);
            const float sn = sinf(v.now.yaw), cs = cosf(v.now.yaw);
            const float sp = fabsf(v.speed);
            const float front = s.base * .5f + s.front, rear = s.base * .5f + s.rear;
            VehBox b{};
            b.x = v.now.x; b.y = v.now.y; b.z = v.now.z;
            b.sn = sn; b.cs = cs;
            b.vx = sn * v.speed; b.vz = cs * v.speed; b.speed = sp;
            b.front = front; b.rear = rear; b.half = s.half;
            b.rad = (std::max)(front, rear) + s.half;
            b.kind = v.doing == traffic::Parked ? uint8_t(3) : uint8_t(0);
            b.heavy = v.kind == traffic::BusK || v.kind == traffic::Coach || v.kind == traffic::Lorry;
            b.bell = false;
            add(b);
        }
    }
    for (int i = 0; w.rides && i < w.nrides; ++i) {
        const auto& r = w.rides[i];
        if (fabsf(r.x - w.x) > lim || fabsf(r.z - w.z) > lim) continue;
        VehBox b{};
        b.x = r.x; b.y = r.y; b.z = r.z;
        b.sn = sinf(r.yaw); b.cs = cosf(r.yaw);
        b.vx = r.vx; b.vz = r.vz; b.speed = hypotf(r.vx, r.vz);
        b.front = r.front; b.rear = r.rear; b.half = r.half;
        b.rad = (std::max)(r.front, r.rear) + r.half;
        b.kind = r.kind == 2 ? uint8_t(4) : r.kind == 1 ? uint8_t(2) : uint8_t(1);
        b.heavy = false;
        b.bell = r.bell;
        add(b);
    }
    for (int i = 0; w.parked && i < w.nparked; ++i) {
        const auto& c = w.parked[i];
        if (fabsf(c.x - w.x) > lim || fabsf(c.z - w.z) > lim) continue;
        VehBox b{};
        b.x = c.x; b.y = c.y; b.z = c.z;
        b.sn = sinf(c.yaw); b.cs = cosf(c.yaw);
        b.front = c.front; b.rear = c.rear; b.half = c.half;
        b.rad = (std::max)(c.front, c.rear) + c.half;
        b.kind = 3;
        add(b);
    }
}

bool Walkers::safe_spot(const Man& m, float tx, float tz, const Scene& w, bool allow_road) const {
    const Net& n = *net_;
    const int s = n.lies(tx, tz);
    if (s < 0 || (s & 16) || (s & 7) == 6) return false;
    const int sm = n.lies((m.x + tx) * .5f, (m.z + tz) * .5f);
    if (sm < 0 || (sm & 16) || (sm & 7) == 6) return false;
    if (!allow_road && (s & 8) && !(n.lies(m.x, m.z) & 8)) return false;
    if (w.solid && w.solid(m.x, m.z, tx, tz)) return false;
    const float y0 = n.height(m.x, m.z), y1 = n.height(tx, tz);
    if (y1 < y0 - .45f * M) return false;
    for (int i = 0; i < w.nboxes; ++i) {
        const auto& b = w.boxes[i];
        const float rx = tx - b.x, rz = tz - b.z;
        if (rx * rx + rz * rz > 4.5f * M * 4.5f * M) continue;
        if (fabsf(rx * b.fx + rz * b.fz) < b.hd + .16f * M && fabsf(rx * b.fz - rz * b.fx) < b.hw + .16f * M)
            return false;
    }
    if (w.obstacle && fabsf(tx - w.x) < 44 * kBlock && fabsf(tz - w.z) < 44 * kBlock) {
        const float dx = tx - m.x, dz = tz - m.z;
        if (dx * dx + dz * dz > 4.f) {
            float nx, nz;
            if (w.obstacle(m.x, y0 + 280.f, m.z, dx, 0.f, dz, nx, nz)) return false;
        }
    }
    return true;
}

bool Walkers::clear_of_vehs(float x, float y, float z, float pad, const Man* from) const {
    if (vehs_.empty()) return true;
    const int vcx = int(clampf(x / kVCell, 0.f, kVCells - 1.f));
    const int vcz = int(clampf(z / kVCell, 0.f, kVCells - 1.f));
    for (int vi = (std::max)(vcx - 1, 0); vi <= (std::min)(vcx + 1, kVCells - 1); ++vi)
        for (int vj = (std::max)(vcz - 1, 0); vj <= (std::min)(vcz + 1, kVCells - 1); ++vj)
            for (int16_t vk = vcell_[size_t(vi) * kVCells + size_t(vj)]; vk >= 0; vk = vnext_[size_t(vk)]) {
                const VehBox& b = vehs_[size_t(vk)];
                if (fabsf(b.y - y) > 700.f) continue;
                const float dx = x - b.x, dz = z - b.z;
                if (fabsf(dx) > b.rad + pad + M || fabsf(dz) > b.rad + pad + M) continue;
                const float along = dx * b.sn + dz * b.cs, side = fabsf(dx * b.cs - dz * b.sn);
                if (side < b.half + pad && along > -b.rear - pad && along < b.front + pad) {
                    if (from) { // JOY q_folk. Already inside the margin: only outward.
                        const float ox=from->ox-b.x, oz=from->oz-b.z;
                        const auto gap=[&](float a,float s) {
                            return (std::max)(s-b.half,(std::max)(a-b.front,-a-b.rear));
                        };
                        if (gap(along,side)>gap(ox*b.sn+oz*b.cs,fabsf(ox*b.cs-oz*b.sn))) continue;
                    }
                    return false;
                }
            }
    return true;
}

int Walkers::near_walkers(float x, float z, float reach, int* out, int room) const {
    if (!net_ || cell_.empty() || !out || room <= 0) return 0;
    int n = 0;
    const float r2 = reach * reach;
    const int lo_x = int(clampf((x - reach) / kCell, 0.f, kCells - 1.f));
    const int hi_x = int(clampf((x + reach) / kCell, 0.f, kCells - 1.f));
    const int lo_z = int(clampf((z - reach) / kCell, 0.f, kCells - 1.f));
    const int hi_z = int(clampf((z + reach) / kCell, 0.f, kCells - 1.f));
    for (int i = lo_x; i <= hi_x; ++i)
        for (int j = lo_z; j <= hi_z; ++j)
            for (int32_t k = cell_[size_t(i) * kCells + size_t(j)]; k >= 0; k = next_[size_t(k)]) {
                const Man& m = men_[size_t(k)];
                if (m.doing == Away || m.hid) continue;
                const float dx = m.x - x, dz = m.z - z;
                if (dx * dx + dz * dz > r2) continue;
                out[n++] = int(k);
                if (n >= room) return n;
            }
    return n;
}

void Walkers::dodge_traffic(Man& m, const Scene& w, float dt) {
    if (vehs_.empty()) return;
    const int vcx = int(clampf(m.x / kVCell, 0.f, kVCells - 1.f));
    const int vcz = int(clampf(m.z / kVCell, 0.f, kVCells - 1.f));
    const float my = net_->height(m.x, m.z);
    if (const auto* span = walkbridge::on(*net_, m.way)) // JOY wheels
        if (walkbridge::height(*span, m.s, m.x, m.z, my) > my + 700) return;
    const bool allow_road = m.crossing || m.over >= 0 || m.doing == Board || (net_->lies(m.x, m.z) & 8) != 0;
    const float pad = m.doing == Board ? .19f * M : .24f * M;
    const float max_step = 2.8f * M * dt;
    // JOY folk: a dodge and a stride share one step.
    const float max_disp = m.gait() * dt;
    const auto accept = [&](float tx, float tz) -> bool {
        const float ddx = tx - m.ox, ddz = tz - m.oz;
        const float disp = hypotf(ddx, ddz);
        if (disp > max_disp) {
            const float sc = max_disp / disp;
            tx = m.ox + ddx * sc;
            tz = m.oz + ddz * sc;
        }
        if (!safe_spot(m, tx, tz, w, allow_road)) return false;
        m.x = tx; m.z = tz;
        return true;
    };
    for (int vi = (std::max)(vcx - 1, 0); vi <= (std::min)(vcx + 1, kVCells - 1); ++vi)
        for (int vj = (std::max)(vcz - 1, 0); vj <= (std::min)(vcz + 1, kVCells - 1); ++vj)
            for (int16_t vk = vcell_[size_t(vi) * kVCells + size_t(vj)]; vk >= 0; vk = vnext_[size_t(vk)]) {
                const VehBox& b = vehs_[size_t(vk)];
                if (fabsf(b.y - my) > 700.f) continue;
                const float dx = m.x - b.x, dz = m.z - b.z;
                if (fabsf(dx) > b.rad + pad + M || fabsf(dz) > b.rad + pad + M) continue;
                const float along = dx * b.sn + dz * b.cs;
                const float side = dx * b.cs - dz * b.sn;
                const float f_lim = b.front + pad, r_lim = b.rear + pad, h_lim = b.half + pad;
                if (along >= f_lim || along <= -r_lim || fabsf(side) >= h_lim) continue;

                // If the walker started outside this vehicle and walked into it this step, slide along its face.
                const float odx = m.ox - b.x, odz = m.oz - b.z;
                const float o_along = odx * b.sn + odz * b.cs;
                const float o_side = odx * b.cs - odz * b.sn;
                const bool was_out = o_along >= f_lim - 2.f || o_along <= -r_lim + 2.f || fabsf(o_side) >= h_lim - 2.f;
                if (was_out && b.speed <= 1.2f * M) {
                    float ca = along, cs_ = side;
                    if (fabsf(o_side) >= h_lim - 2.f) cs_ = copysignf(h_lim + 2.f, o_side);
                    else if (o_along >= f_lim - 2.f) ca = f_lim + 2.f;
                    else ca = -r_lim - 2.f;
                    const float tx = b.x + b.sn * ca + b.cs * cs_;
                    const float tz = b.z + b.cs * ca - b.sn * cs_;
                    if (hypotf(tx - m.ox, tz - m.oz) <= max_disp && safe_spot(m, tx, tz, w, allow_road)) {
                        m.x = tx; m.z = tz;
                        continue;
                    }
                    if (safe_spot(m, m.ox, m.oz, w, allow_road)) { m.x = m.ox; m.z = m.oz; continue; }
                }

                // Choose the cleanest, shortest safe exit direction (never ahead of a moving vehicle's bumper).
                const float d_side = h_lim - fabsf(side);
                const float d_front = f_lim - along;
                const float d_rear = r_lim + along;
                const float s_dir = side >= 0.f ? 1.f : -1.f;
                struct Exit { float nx, nz, need; };
                Exit ex[4];
                int ne = 0;
                if (b.speed > .8f * M || d_side <= (std::min)(d_front, d_rear) + .12f * M) {
                    ex[ne++] = {b.cs * s_dir, -b.sn * s_dir, d_side};
                    ex[ne++] = {-b.cs * s_dir, b.sn * s_dir, h_lim + fabsf(side)};
                    ex[ne++] = {-b.sn, -b.cs, d_rear};
                    if (b.speed <= .8f * M) ex[ne++] = {b.sn, b.cs, d_front};
                } else if (d_rear <= d_front) {
                    ex[ne++] = {-b.sn, -b.cs, d_rear};
                    ex[ne++] = {b.cs * s_dir, -b.sn * s_dir, d_side};
                    ex[ne++] = {b.sn, b.cs, d_front};
                    ex[ne++] = {-b.cs * s_dir, b.sn * s_dir, h_lim + fabsf(side)};
                } else {
                    ex[ne++] = {b.sn, b.cs, d_front};
                    ex[ne++] = {b.cs * s_dir, -b.sn * s_dir, d_side};
                    ex[ne++] = {-b.sn, -b.cs, d_rear};
                    ex[ne++] = {-b.cs * s_dir, b.sn * s_dir, h_lim + fabsf(side)};
                }
                const bool moving_m = m.doing == Walk || m.doing == Hurry || m.doing == Run;
                for (int k = 0; k < ne; ++k) {
                    const float push = (std::min)(ex[k].need + .04f * M, max_step);
                    const float tx = m.x + ex[k].nx * push, tz = m.z + ex[k].nz * push;
                    if (accept(tx, tz)) {
                        if (moving_m) { m.vx += ex[k].nx * 1.2f * M; m.vz += ex[k].nz * 1.2f * M; }
                        break;
                    }
                }
            }
}
void Walkers::alight_at(int stop, const Scene& w) {
    Net& n = *net_;
    if (stop < 0 || stop >= int(n.stops.n) || spare_.size() < 8) return;
    StopBoard& h = n.halt[stop];
    const Stop& st = n.stops[stop];
    if (st.place == kNowhere || st.place >= n.places.n) { h.arrived = 0; return; }
    const Place& p = n.places[st.place];
    if (hypotf(p.x - w.x, p.z - w.z) > reach_ * .85f) { h.arrived = 0; return; }
    const float yaw = p.yaw * (2 * kPi / 65536), fx = sinf(yaw), fz = cosf(yaw);
    const float bx = (h.dx != 0.f || h.dz != 0.f) ? h.dx - fx * .55f * M : p.x - fx * .45f * M;
    const float bz = (h.dx != 0.f || h.dz != 0.f) ? h.dz - fz * .55f * M : p.z - fz * .45f * M;
    // Pick a citizen not currently out and step them off the bus toward a nearby shop/work/home place
    int dest = -1;
    for (int k = 0; k < 3 && dest < 0; ++k) {
        const uint32_t kind = k == 0 ? Shop : k == 1 ? Office : Home;
        dest = pick(tick_ * 31u + uint32_t(stop) * 17u + uint32_t(k), 1u << kind, p.x, p.z, 45 * kBlock);
    }
    if (dest < 0 || dest == int(st.place)) { h.arrived = 0; return; }
    for (uint32_t tries = 0; tries < 24 && h.arrived > 0 && spare_.size() >= 8; ++tries) {
        const uint32_t c = (tick_ * 131u + uint32_t(stop) * 977u + tries * 29u) % citizens_;
        if (slot_[c] >= 0 || kept_[c]) continue;
        if (book_ && (book_->extra(c) & Child)) continue;
        uint16_t way = p.way;
        float s = p.s;
        const int me = spare_.back();
        spare_.pop_back();
        Man m;
        m.id = c;
        m.pace = pace(c);
        m.lane = span(c, 12, -1.f, 1.f);
        m.extra = book_ ? book_->extra(c) : uint8_t(chance(c, 13) < .4f ? Bag : 0);
        m.purpose = ToShop;
        m.there = Away;
        m.way = way;
        m.s = s;
        const float spread = float(h.arrived - 1) * .55f * M;
        m.x = m.ox = bx + fz * spread;
        m.z = m.oz = bz - fx * spread;
        if (!clear_of_vehs(m.x, n.height(m.x, m.z), m.z, .20f * M)) {
            m.x = m.ox = p.x - fx * .75f * M + fz * spread;
            m.z = m.oz = p.z - fz * .75f * M - fx * spread;
        }
        m.yaw = m.oyaw = yaw + kPi;
        m.doing = Walk;
        m.place = m.aim = int16_t(dest);
        m.phase = chance(c, 15);
        slot_[c] = me;
        men_[me] = m;
        set_out(men_[me], me, dest);
        Walker& o = out_[me];
        o = Walker{};
        o.id = c;
        o.look = draw(c, 0x10);
        o.was = o.now = {m.x, n.height(m.x, m.z), m.z, m.yaw};
        o.doing = Walk;
        --h.arrived;
        break;
    }
}
void Walkers::step(const Scene& w, const Traffic& traffic) {
    if (!net_ || men_.empty()) return;
    const auto began = micros();
    traffic_ = &traffic;
    Net& n = *net_;
    ++tick_;
    rain_ = w.rain;
    routes_ = 0;
    rate_ = clampf(w.rate, 1.f, 240.f);
    plan_ = w.plan >= 0 ? w.plan : (w.day % 7 + 6) % 7;
    if (tick_ == 1) reach_ = set_.reach;
    build_vehs(w);
    for (uint32_t s = 0; s < n.halt.size(); ++s)
        if (n.halt[s].arrived > 0 && n.halt[s].bus >= 0 && (tick_ + s) % 18 == 0) alight_at(int(s), w);
    for (Sight& s : sights_) s.left -= kStep;
    sights_.erase(std::remove_if(sights_.begin(), sights_.end(), [](const Sight& s) { return s.left <= 0; }),
                  sights_.end());
    view_={{w.lx,w.lz},{w.pvx/M,w.pvz/M}}; // JOY q_folk
    shunning();
    populate(w);
    if (minds_her(w)) leave_room(w);
    LIFE_LAP("walkers fill");
    // Give newly bound slots staggered steps during the fade. They
    // interpolate as on the next street and resume full cadence near her
    // before the picture comes back.
    const bool covered = fill_ > 3;
    // Leave time for floors, interpolation and the crossing boards even
    // on a busy first second. A late batch can hold its last pose until
    // its next turn. Never skip the boards or rewind an interpolated step.
    bool hold = false;
    if (fill_) deadline_ = began + 2050;
    if (tick_ % 60 == 0) {
        for (float& c : crowd_) c *= .6f;
        for (const Man& m : men_)
            if (m.doing != Away && m.way < crowd_.size()) {
                const float wide = clampf((m.left + m.right) / M + .6f, 1.f, 6.f),
                            length = (std::max)(n.ways[m.way].length / M, 4.f);
                crowd_[m.way] += .4f / (wide * length);
            }
    }
    stats_.out = stats_.waiting = stats_.queueing = stats_.sitting = stats_.stuck = stats_.stepped = 0;
    for (size_t i = 0; i < men_.size(); ++i) {
        if (deadline_ && !(i & 15) && !hold) hold = micros() >= deadline_;
        Man& m = men_[i];
        if (m.doing == Away) continue;
        if (diverted && out_[i].doing != Away && diverted(out_[i])) {
            out_[i].was = out_[i].now; out_[i].touch = 0; ++stats_.out; continue;
        }
        const uint32_t turn = (tick_ + uint32_t(i)) % m.every;
        if (turn == 0 && hold && m.over < 0 && !m.crossing) {
            m.ox = m.x;
            m.oz = m.z;
            m.oyaw = m.yaw;
            // At the end of the interpolation the previous pose is
            // already at the destination. Reuse it for this interval.
            Walker& last = out_[i];
            if (covered && m.doing == Walk && last.doing == Walk && last.place == m.place &&
                !m.hid && !last.hid && last.now.x == m.x && last.now.z == m.z) {
                last.was = last.now;
                last.touch = 0;
                last.speed = 0;
                last.doing = Stand;
                ++stats_.out;
                continue;
            }
        } else if (turn == 0) {
            const float d = hypotf(m.x - w.x, m.z - w.z), e = w.watched ? hypotf(m.x - w.ex, m.z - w.ez) : d;
            const float near = (std::min)(d, e);
            const int every = covered ? (near < 32*kBlock ? 2 : 4) : near < 32*kBlock ? 1 : near < 60*kBlock ? 2 : 4;
            // Integrate over exactly the ticks that will show this step.
            if ((tick_ + uint32_t(i)) % every == 0) m.every = uint8_t(every);
            m.folded = (std::max)(0.f, m.folded - m.every * kStep);
            bool up = w.rain > .2f && m.folded <= 0 && !(m.extra & (Bag | Uniform)) && m.doing != Lie &&
                      m.doing != Sit && m.doing != Browse && chance(m.id, 45) < .58f;
            if (up && w.canopy && (!(m.extra & Umbrella) || (tick_ + uint32_t(i)) % 8 == 0) &&
                !w.canopy(m.x, out_[i].now.y, m.z)) { m.folded = 2; up = false; }
            const uint32_t umbrella = up ? Umbrella : 0;
            m.extra = uint8_t((m.extra & ~Umbrella) | umbrella);
            LIFE_LAP("walkers canopy");
            const float hx = m.x - w.px, hz = m.z - w.pz;
            const bool by_her = minds_her(w) && hx * hx + hz * hz < 64 * M * M;
            if (by_her) { m.by.live = true; sense(m, int(i), w, m.every * kStep); }
            else if (m.by.live) { m.by = {}; m.bend = {}; m.outer = false; m.kerb_check=0; m.inland={}; }
            think(m, int(i), w, m.every * kStep);
            LIFE_LAP("walkers think");
            const bool escaping = m.at==fight::origin+int(m.id) && fight::fleeing(m.id); // FEEL
            if (!escaping && m.doing != Away && !m.hid && m.doing != Walk && m.doing != Hurry && m.doing != Run &&
                m.doing != Sit && m.doing != Lie) {
                space(m, int(i), w, m.every * kStep);
                dodge_traffic(m, w, m.every * kStep);
            }
            if (by_her && !escaping) touched(m, int(i), w, m.every * kStep);
            // Whoever she touches is nudged aside, standing or walking.
            if (!escaping && w.person && !minds_her(w) && m.doing != Away && m.doing != Sit && m.doing != Lie && m.doing != Board) {
                float dx = m.x - w.px, dz = m.z - w.pz, l = hypotf(dx, dz);
                const float rad = w.phalf + .8f * kRadius;
                if (l < rad && w.phalf < .5f * M) {
                    if (l < 1) { dx = -w.pvz; dz = w.pvx; l = (std::max)(hypotf(dx, dz), 1.f); }
                    const float go = (std::min)(rad - l, 2.6f * M * m.every * kStep) / l;
                    if (!(n.lies(m.x + dx * go * 3, m.z + dz * go * 3) & 16)) { m.x += dx * go; m.z += dz * go; }
                }
            }
            if (by_her && !escaping && !m.hid) pass_step(m,int(i),w,m.every*kStep);
            // JOY folk: the shoulder, traffic and a passing player can all
            // ask for the same foot. Commit their combined step only once.
            if (!escaping && !m.leapt && !m.hid && m.doing != Away) {
                const float dt = m.every * kStep, dx = m.x-m.ox, dz = m.z-m.oz;
                const float reach = m.gait() * dt;
                const float stride = hypotf(dx,dz);
                const bool waiting = m.doing==Stand || give_way(m,int(i),tick_);
                const bool planted = waiting && !by_her && stride < .2f*M*dt;
                if (!m.course.take(planted ? 0.f : dx,planted ? 0.f : dz,dt) || planted) {
                    m.x = m.ox; m.z = m.oz;
                    if (!planted) m.vx = m.vz = 0;
                } else if (stride > reach) { m.x = m.ox+dx*reach/stride; m.z = m.oz+dz*reach/stride; }
            }
            ++stats_.stepped;
            LIFE_LAP("walkers space");
            if (m.doing == Away) continue;
        }
        ++stats_.out;
        // What he shows.
        Walker& o = out_[i];
        const float f = float((tick_ + uint32_t(i)) % m.every + 1) / m.every;
        o.was = o.now;
        o.now.x = m.ox + (m.x - m.ox) * f;
        o.now.z = m.oz + (m.z - m.oz) * f;
        o.now.yaw = o.was.yaw + turn_to(o.was.yaw, m.oyaw + turn_to(m.oyaw, m.yaw) * f);
        const bool over = n.ways[m.way].kind == Over;
        o.now.y = n.height(o.now.x, o.now.z) - (over && n.lies(o.now.x, o.now.z) & 8 ? kKerb : 0.f);
        if (const auto* span = walkbridge::on(n, m.way)) // JOY wheels
        {
            o.now.y = walkbridge::keep(*span, m.s, o.now.x, o.now.z, o.now.y);
            const float ex = o.now.x - o.was.x, ez = o.now.z - o.was.z, l = hypotf(ex, ez), most = hypotf(m.vx, m.vz) * kStep * 1.3f + 9;
            if (l > most && l < 2 * M) {                      // round the corner at the head of the stairs, no hop
                o.now.x = o.was.x + ex * most / l; o.now.z = o.was.z + ez * most / l;
                o.now.y = walkbridge::height(*span, m.s, o.now.x, o.now.z, n.height(o.now.x, o.now.z));
            }
        }
        else if (covered && hold && o.now.x == o.was.x && o.now.z == o.was.z)
            o.now.y = o.was.y;
        else if (w.floor && fabsf(o.now.x - w.x) < 42 * kBlock && fabsf(o.now.z - w.z) < 42 * kBlock) {
            // Asked for again where he has moved; who stands keeps his floor, and from twenty metres on nobody sees a kerb a tick late.
            const float hx = o.now.x - w.x, hz = o.now.z - w.z, ex = o.now.x - w.ex, ez = o.now.z - w.ez, ground = o.now.y;
            const float d2 = w.watched ? (std::min)(hx * hx + hz * hz, ex * ex + ez * ez) : hx * hx + hz * hz;
            const bool stood = fabsf(o.now.x - m.fax) < .5f && fabsf(o.now.z - m.faz) < .5f && fabsf(ground - m.fay) < 1.f;
            // JOY wheels. A stair edge or a kerb can fall between two samples.
            const uint32_t wait = stood ? 12 : d2 < 1600*M*M || fabsf(m.lift) > 4 ? 1 : d2 < 4900*M*M ? 2 : 4;
            const bool jumped = fabsf(o.now.x - m.fax) + fabsf(o.now.z - m.faz) > .6f * M;
            if ((tick_ + uint32_t(i)) % wait == 0 || jumped) {
                o.now.y = w.floor(o.now.x, ground, o.now.z);
                m.fax = o.now.x; m.faz = o.now.z; m.fay = ground; m.lift = o.now.y - ground;
            } else o.now.y = ground + m.lift;
        }
        // JOY q_folk. A delayed step or a bridge correction can leave
        // the displayed feet behind the simulated feet for several ticks.
        if (!m.leapt && !m.hid && o.doing!=Away && o.id==m.id) {
            const float dx=o.now.x-o.was.x, dz=o.now.z-o.was.z, reach=m.gait()*kStep;
            if (dx*dx+dz*dz>reach*reach) {
                const float f_=reach/hypotf(dx,dz);
                o.now.x=o.was.x+dx*f_; o.now.z=o.was.z+dz*f_;
            }
        }
        // JOY folk: a kerb can appear all at once between floor samples.
        // Let the feet take it over several ticks. A lift owns its own ride.
        o.now.y = o.was.y + clampf(o.now.y - o.was.y, -13.f, 13.f);
        LIFE_LAP("walkers floor");
#ifdef WITH_RIDES
        if (toys::walker(o.now.x,o.now.y,o.now.z,o.was.y,m.id,o.now.x-o.was.x,o.now.z-o.was.z)) { // JOY toys // JOY folk // JOY mend2
            m.x=m.ox=o.now.x; m.z=m.oz=o.now.z;
        }
#endif
        LIFE_LAP("walkers toys");
        // On a ramp the rail can be above one end of a level shin
        // probe. Check the actual swept segment at waist height too.
        if (w.obstacle && o.now.x > 320*kBlock && o.now.z > 65*kBlock && o.now.z < 102*kBlock &&
            hypotf(o.now.x-o.was.x,o.now.z-o.was.z) > 2) {
            float nx, nz;
            if (o.now.y < o.was.y - .55f*M ||
                w.obstacle(o.was.x,o.was.y+400,o.was.z,o.now.x-o.was.x,o.now.y-o.was.y,o.now.z-o.was.z,nx,nz)) {
                m.x = m.ox = o.now.x = o.was.x;
                m.z = m.oz = o.now.z = o.was.z;
                o.now.y = o.was.y;
                m.vx = m.vz = 0;
            }
        }
        o.speed = hypotf(m.vx, m.vz);
        const float last_phase=o.phase;
        o.phase = m.phase;
        o.id = m.id;
        o.doing = m.doing == Hurry && m.brisk > 2.6f * M && o.speed > 1.9f * M ? uint8_t(Run) : m.doing;
        o.purpose = m.purpose;
        o.extra = m.extra;
        o.place = m.place;
        o.with = m.with;
        // Keep his route and his place in line. Show the feet that actually
        // moved, with a little patience before changing pose at a slow turn.
        const float actual = hypotf(o.now.x - o.was.x, o.now.z - o.was.z) / kStep;
        const bool going = m.doing == Walk || m.doing == Hurry || m.doing == Run;
        if (actual > .21f * M) m.rest = 0;
        else if (actual < .12f * M) m.rest += kStep;
        const bool waiting = give_way(m, int(i), tick_ - turn); // JOY wheels
        if (going && (m.rest > .23f || waiting)) { o.doing = Stand; o.speed = 0; }
        if ((m.doing == Queue || m.doing == WaitKerb || m.doing == Browse) && actual > .25f * M && !waiting) o.doing = Walk; // JOY wheels
        // JOY q_folk. Use the distance left after steering and planting.
        // Seat ownership starts before the walk to the assigned place
        // is finished. Sit only once the feet have reached that place.
        const bool arriving=(m.doing==Sit || m.doing==Lie) && m.seated;
        const bool afoot=going || m.doing==Stand || m.doing==Talk || m.doing==Browse || m.doing==WaitKerb ||
                         m.doing==Queue || m.doing==Call || m.doing==Gape || m.doing==Lean;
        if (m.by.step==0xFF && actual>30 && (arriving || (m.by.live && afoot))) {
            if (o.doing>Run) o.doing=Walk;
            o.speed=actual;
            const float stride=o.doing==Run ? 2.3f*M : .55f*M+.62f*actual;
            o.phase=fmodf(last_phase+actual*kStep/stride,4096.f);
            if (going) m.phase=o.phase;
        }
        const bool walks = o.doing == Walk || o.doing == Hurry || o.doing == Run;
        o.act = walks || m.act == minds::kActInside ? uint8_t(minds::kActNone) : m.act;
        o.as = walks ? m.as : uint8_t(minds::kActNone);
        if (going && !walks) o.act = city::ActWait;
        o.manner = m.manner;
        o.eyes = m.look;
        o.at = m.at;
        o.card = m.card;
        o.arrived = m.arrived;
        o.off = m.off;
        o.barred = m.barred;
        o.hid = m.hid;
        o.leapt = m.leapt;
        o.struck = m.struck;
        m.leapt = false;
        o.touch = m.by.touch;
        m.by.touch = 0;
        // Shoulders over hips go so far (29 degrees at 127, city_people.h); for the rest he turns as a whole.
        const float layer = clampf(m.by.turned, -.5f, .5f);
        o.turned = int8_t(layer / .5f * 127);
        o.now.yaw -= m.by.turned - layer;
        for (int k = 0; k < 2; ++k) o.sway[k] = int8_t(m.by.sway[k] * 127);
        o.kerb_look=m.kerb_check>0 && m.kerb_check<.4f ? (m.kerb_check<.2f ? 1 : -1) : 0;
        o.glances = m.by.eyes > 0 || m.by.back > 0;
        o.smiles = m.by.smile > 0;
        o.react = m.by.step != 0xFF ? m.by.step : m.by.after > 0 ? uint8_t(m.by.round_ > 0 ? city::ActLooksAfterRight : city::ActLooksAfterLeft) : uint8_t(0xFF);
        o.gives = m.by.u != 0 || m.by.ex != 0 || m.by.ez != 0;
        if (m.hid) o.doing = Away;
        const float t = chance(m.id, 46);
        o.mood = m.fear > 0                                          ? uint8_t(Scared)
                 : m.mood == Scared && m.struck                      ? uint8_t(Scared)
                 : m.stuck > 4 || m.doing == WaitKerb && m.wait > 25 ? uint8_t(Angry)
                 : m.doing == Gape                                   ? uint8_t(Wary)
                 : w.hour > 17 && m.purpose == ToHome && t < .4f     ? uint8_t(Tired)
                 : t > .7f || m.with >= 0 && t > .4f                 ? uint8_t(Cheerful)
                                                                     : uint8_t(Calm);
        // The board.
        if (over && m.crossing) m.over = n.ways[m.way].crossing;
        else if (m.over >= 0) {
            // Off it at last? The raster is coarse: who stands about beside the kerb is.
            if (!(n.lies(o.now.x, o.now.z) & 8) || m.doing != Walk && m.doing != Hurry && m.doing != Run) m.over = -1;
        }
        if (m.over >= 0) {
            const int xi = m.over;
            const Crossing& x = n.crossings[xi];
            const float vx = m.vx, vz = m.vz, nx = -x.dz, nz = x.dx, c = (m.x - x.x) * nx + (m.z - x.z) * nz,
                        go = (vx * nx + vz * nz) * 1.4f;
            const float lo = (std::min)(c, c + go) - .35f * M, hi = (std::max)(c, c + go) + .35f * M,
                        all = x.left + x.right;
            const int i0 = int(clampf((x.left - hi) / all * 32, 0.f, 31.f)),
                      i1 = int(clampf((x.left - lo) / all * 32, 0.f, 31.f));
            n.cross[xi].next |= (i1 >= 31 ? 0xFFFFFFFFu : (1u << (i1 + 1)) - 1) & ~((1u << i0) - 1);
        } else if (m.crossing && m.leg < m.nleg && n.ways[m.route[m.leg] & 0x7FFF].crossing >= 0) {
            CrossBoard& b = n.cross[n.ways[m.route[m.leg] & 0x7FFF].crossing];        // one foot off the kerb
            b.gather = uint8_t((std::min)(int(b.gather) + 1, 200));
        }
        if (m.doing == WaitKerb && m.with < 0 && m.leg < m.nleg) {
            const int xi = n.ways[m.route[m.leg] & 0x7FFF].crossing;
            if (xi >= 0) {
                n.cross[xi].gather = uint8_t((std::min)(int(n.cross[xi].gather) + 1, 200));
                n.cross[xi].asking = (std::max)(n.cross[xi].asking, m.wait);
            }
            ++stats_.waiting;
        }
        if (m.doing == Queue || m.doing == Board) ++stats_.queueing;
        if (m.doing == Sit || m.doing == Lie || m.doing == Lean) ++stats_.sitting;
        if (m.stuck > 6) ++stats_.stuck;
        if (!over && !m.crossing && m.over < 0 && m.doing != WaitKerb) {
            const int s = n.lies(m.x, m.z);
            if (s >= 0 && s & 8 && n.lies(m.x + 150, m.z) & 8 && n.lies(m.x - 150, m.z) & 8 &&
                n.lies(m.x, m.z + 150) & 8 && n.lies(m.x, m.z - 150) & 8 && m.fear <= 0)
                ++stats_.astray;
        }
    }
    LIFE_LAP("walkers show");
    deadline_ = 0;
    if (fill_) --fill_;
    if (!covered && tick_ % 9 == 0) conversations(w);
    stats_.most_stuck = (std::max)(stats_.most_stuck, stats_.stuck);
    for (CrossBoard& b : n.cross) {
        b.on = b.next;
        b.next = 0;
        b.waiting = b.gather;
        b.gather = 0;
        b.asks = b.asking;
        b.asking = 0;
    }
    for (StopBoard& h : n.halt) { if (h.boarding) --h.boarding; }
    stats_.abroad_all = abroad_;
    stats_.walkers_us = int(micros() - began);
}
int Walkers::last_lost() const { return lost_; }
Pose Walkers::pose(int slot, float t) const {
    const Walker& w = out_[slot];
    return {w.was.x + (w.now.x - w.was.x) * t, w.was.y + (w.now.y - w.was.y) * t, w.was.z + (w.now.z - w.was.z) * t,
            w.was.yaw + turn_to(w.was.yaw, w.now.yaw) * t};
}

// ------------------------------------------------------------------------------------------------ what happens to them
void Walkers::alarm(float x, float z, float reach) {
    for (size_t i = 0; i < men_.size(); ++i) {
        Man& m = men_[i];
        if (m.doing == Away || m.doing == Board || hypotf(m.x - x, m.z - z) > reach) continue;
        flee(m, int(i), x, z);
    }
}
#include "city_walk_off.inl"
#include "city_walk_crowd.inl"
void Walkers::flee(Man& m, int me, float x, float z) {
    leave_place(m, me);
    m.halt = m.trip = m.goal = m.hid = m.aside = false;
    m.off = m.haste = 0;
    m.act = minds::kActNone;
    m.fear = 10 + 12 * dice_.unit();
    m.fx = x;
    m.fz = z;
    m.fled = false;
    if (m.with >= 0) m.with = -1;
    m.crossing = true;
    m.doing = Run;
    m.nleg = 0;
    m.last = false;
}
void Walkers::explain(int slot, char* text, int size) const {
    const Man& m = men_[slot];
    const Way& w = net_->ways[m.way];
    snprintf(
        text, size_t(size),
        "#%u slot %d at %.2f %.2f doing %d purpose %d place %d kind %d way %d kind %d back %d s %.1f of %.1f d "
        "%.2f (%.2f %.2f) leg %d of %d last %d next %d v %.2f stuck %.0f wait %.0f with %d%s%s fear %.0f over %d",
        m.id, slot, m.x / kBlock, m.z / kBlock, m.doing, m.purpose, m.place,
        m.place >= 0 ? net_->places[m.place].kind : -1, m.way, w.kind, m.back, m.s / M, w.length / M, m.d / M,
        -m.right / M, m.left / M, m.leg, m.nleg, m.last, m.leg < m.nleg ? m.route[m.leg] & 0x7FFF : -1,
        hypotf(m.vx, m.vz) / M, m.stuck, m.wait, m.with, m.crossing ? " crossing" : "", m.bold ? " bold" : "", m.fear,
        m.over);
}
void Walkers::spectacle(float x, float z, float seconds) {
    if (sights_.size() < 8) sights_.push_back({x, z, seconds});
}
int Walkers::set_down(uint32_t c, float x, float z, float yaw) {
    if (!net_ || c >= citizens_ || spare_.empty()) return -1;
    if (slot_[c] >= 0) remove(slot_[c]);
    Man m;
    if (!way_at(x, z, 24 * M, m.way, m.s)) return -1;
    m.id = c;
    m.pace = pace(c);
    m.lane = span(c, 12, -1.f, 1.f);
    if (book_) m.extra = book_->extra(c);
    m.purpose = ToWork;
    m.there = Away;
    m.place = m.aim = int16_t((std::max)(works_at(c), 0));
    m.x = m.ox = x; m.z = m.oz = z; m.yaw = m.oyaw = yaw;
    m.doing = Stand;
    m.halt = m.aside = m.near_ = true;
    m.act = city::ActStand;
    m.ask = 0;
    m.until = 8;
    float l, r;
    const Spot q = net_->walk(m.way, m.s, 0, l, r);
    m.left = l; m.right = r;
    m.d = (x - q.x) * -cosf(q.yaw) + (z - q.z) * sinf(q.yaw);
    const int me = spare_.back();
    spare_.pop_back();
    men_[me] = m;
    slot_[c] = me;
    kept_[c] = 1;
    Walker& o = out_[me];
    o = Walker{};
    o.id = c;
    o.look = draw(c, 0x10);
    o.was = o.now = {x, net_->height(x, z), z, yaw};
    o.doing = Stand;
    o.purpose = ToWork;
    o.place = m.place;
    o.with = -1;
    return me;
}
void Walkers::take_in(uint32_t c) {
    if (c >= citizens_) return;
    if (slot_[c] >= 0) remove(slot_[c]);
    kept_[c] = 0;
}
void Walkers::release(uint32_t c) {
    if (c >= citizens_) return;
    kept_[c] = 0;
    if (slot_[c] < 0) return;
    Man& m = men_[slot_[c]];
    if (m.with >= 0) rouse(m, slot_[c]);
    m.near_ = false;
    m.aside = true;
    m.ask = 0;
}
void Walkers::go_alone(uint32_t c) {
    if (c >= citizens_ || slot_[c] < 0) return;
    Man& m = men_[slot_[c]];
    if (m.with >= 0) rouse(m, slot_[c]);
    m.ask = 0;
}
bool Walkers::go_with(uint32_t c, uint32_t whom) {
    const int a = c < citizens_ ? slot_[c] : -1, b = whom < citizens_ ? slot_[whom] : -1;
    if (a < 0 || b < 0 || a == b || men_[b].with >= 0) return false;
    Man& m = men_[a];
    leave_place(m, a);
    m.halt = m.trip = m.goal = false;
    m.off = 0;
    m.with = int16_t(b);
    m.party = .85f;
    m.doing = Walk;
    m.nleg = m.leg = 0;
    return true;
}
bool Walkers::take(int slot, Handover& out) {
    if (slot < 0 || slot >= int(men_.size()) || men_[slot].doing == Away) return false;
    const Man& m = men_[slot];
    const Walker& w = out_[slot];
    out = {w.now, m.vx, m.vz, m.id, w.look, w.mood, m.extra};
    remove(slot);
    return true;
}
} }
