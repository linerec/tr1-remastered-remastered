// How Kingsmere drives. See city_traffic.h; the lanes, conflicts and crossings are made by laras_home/city/lanes.py.
#include "city_traffic.h"
#include "city_prom.h"
#include "cyclists_guard.h"
#include <algorithm>
#include <cstdio>

namespace trmod { namespace traffic {
namespace {
constexpr float M = kMetre;
constexpr float kPull = 1.7f * M, kBrake = 2.2f * M, kHard = 8.f * M;
constexpr float kNear = .40f * M;                       // room between two that pass each other
constexpr float kFar = 1e9f;
constexpr int kSpare = 6;

Shape shapes[Kinds] = {
    // front        base         rear         half         wheel       pull       top
    {.75f * M, 2.45f * M, .60f * M, .80f * M, .29f * M, 1.7f * M, 38.f * M},        // hatchback
    {.85f * M, 2.65f * M, 1.0f * M, .86f * M, .30f * M, 1.8f * M, 42.f * M},        // saloon
    {.85f * M, 2.70f * M, 1.05f * M, .86f * M, .30f * M, 1.7f * M, 42.f * M},       // estate car
    {.65f * M, 2.90f * M, .90f * M, .88f * M, .31f * M, 1.4f * M, 32.f * M},        // cab
    {.90f * M, 2.90f * M, .95f * M, .97f * M, .33f * M, 1.4f * M, 32.f * M},        // van
    {1.3f * M, 3.90f * M, 1.6f * M, 1.15f * M, .45f * M, 1.0f * M, 24.f * M},       // lorry
    {2.2f * M, 5.10f * M, 2.1f * M, 1.22f * M, .48f * M, 1.0f * M, 20.f * M},       // bus
    {.85f * M, 2.65f * M, 1.0f * M, .86f * M, .30f * M, 2.8f * M, 50.f * M},        // police
    {1.0f * M, 3.40f * M, 1.2f * M, 1.00f * M, .34f * M, 2.0f * M, 40.f * M},       // ambulance
    {1.5f * M, 3.80f * M, 2.1f * M, 1.20f * M, .50f * M, 1.5f * M, 30.f * M},       // fire engine
    {.80f * M, 2.10f * M, 1.0f * M, .90f * M, .28f * M, .8f * M, 7.2f * M},         // milk float
    {2.5f * M, 5.00f * M, 2.0f * M, 1.25f * M, .48f * M, .9f * M, 24.f * M},        // coach
    {.90f * M, 2.30f * M, .90f * M, .95f * M, .70f * M, .8f * M, 6.7f * M},         // tractor
    {1.3f * M, 3.90f * M, 1.6f * M, 1.15f * M, .45f * M, 1.1f * M, 24.f * M},       // breakdown lorry
};
bool lamps_needed(const Scene& w) { return w.dim || (!w.watched && (w.hour < 7 || w.hour > 17.5f)) || w.rain > .12f || w.snow > .15f; }
float tail_of(int kind) { return shapes[kind].base + shapes[kind].rear; }
float length_of(int kind) { return shapes[kind].front + tail_of(kind); }

// Seconds to cover a distance from this speed, pulling away up to another.
float time_for(float d, float v, float pull, float top) {
    if (d <= 0) return 0;
    top = (std::max)(top, v);
    const float run = (top * top - v * v) / (2 * pull);
    if (run >= d) return (sqrtf(v * v + 2 * pull * d) - v) / pull;
    return (top - v) / pull + (d - run) / top;
}
float over_day(const float (*t)[2], int n, float hour) {
    hour = std::fmod(hour + 24.f, 24.f);
    for (int i = 1; i < n; ++i)
        if (hour <= t[i][0])
            return t[i - 1][1] + (t[i][1] - t[i - 1][1]) * (hour - t[i - 1][0]) / (t[i][0] - t[i - 1][0]);
    return t[n - 1][1];
}
uint32_t paint(uint32_t seed, int kind) {
    // 0xBBGGRR. What stood in British streets in 1997.
    static const uint32_t cars[] = {0x2a2a96, 0x20207a, 0x7a3a1c, 0x8c5a24, 0xe6e8e8, 0xe6e8e8,
                                    0xb4b0a8, 0xb4b0a8, 0x303a1e, 0x2c5020, 0x2c2a2a, 0x7c96b4,
                                    0x5c4a3a, 0x2c4e8e, 0x6a6a70, 0xa0c4d4, 0x4a1e38, 0x787c3a};
    static const uint32_t vans[] = {0xeceeee, 0xeceeee, 0xe0e4e6, 0x7a3a1c, 0x2020a0, 0x2e7ec8, 0x2c5020};
    static const uint32_t trucks[] = {0xd8dcde, 0x7a3a1c, 0x2020a0, 0x2c5020, 0x3096c8, 0x505050};
    switch (kind) {
    case Cab: return seed % 7 ? 0x121110 : 0x1f1c17;
    case Van: return vans[seed % 7];
    case Lorry: return trucks[seed % 6];
    case BusK: return 0x2a4a16;                          // the corporation's green
    case Police: return 0xf0f0f0;
    case Ambulance: return 0xf0f4f4;
    case FireEngine: return 0x1c1cb4;
    case MilkFloat: return 0x8c4a1e;
    case Coach: return seed % 3 ? 0xdce8ec : 0x7a3a1c;
    case Tractor: return seed % 2 ? 0x20209a : 0x2c5a20;
    case Wrecker: return 0x1ea0e6;
    default: return cars[seed % 18];
    }
}
}

float before_side(int kind, const Pose& at, const float a[3], const float b[3]) {
    const Shape& s = shapes[kind];
    const float sn = sinf(at.yaw), cs = cosf(at.yaw), high = (kind == BusK ? 4.3f : kind == Coach || kind == Lorry ? 3.5f : 1.5f) * M;
    const auto in = [&](const float* p, float* q) { const float x = p[0] - at.x, z = p[2] - at.z; q[0] = x * cs - z * sn; q[1] = p[1] - at.y; q[2] = x * sn + z * cs; };
    const float lo[3] = {-s.half, .1f * M, -s.base * .5f - s.rear}, hi[3] = {s.half, high, s.base * .5f + s.front};
    float p[3], q[3], t0 = 0, t1 = 1;
    in(a, p);
    in(b, q);
    bool inside = true;
    for (int k = 0; k < 3; ++k) {
        const float d = q[k] - p[k];
        inside &= p[k] > lo[k] && p[k] < hi[k];
        if (fabsf(d) < 1e-3f) { if (p[k] < lo[k] || p[k] > hi[k]) return 1; continue; }
        const float u = (lo[k] - p[k]) / d, w = (hi[k] - p[k]) / d;
        t0 = (std::max)(t0, (std::min)(u, w));
        t1 = (std::min)(t1, (std::max)(u, w));
    }
    return inside || t0 > t1 ? 1.f : t0;
}
const Shape& shape(int kind) { return shapes[kind < 0 || kind >= Kinds ? 0 : kind]; }
void set_shape(int kind, const Shape& s) { if (kind >= 0 && kind < Kinds) shapes[kind] = s; }

#include "city_traffic_out.inl"

// ------------------------------------------------------------------------------------------------ beginnings
bool Traffic::start(Net& net, const Settings& s) {
    net_ = &net;
    set_ = s;
    dice_.s = s.seed;
    set_.most = (std::max)(8, (std::min)(s.most, 2000));
    if (!net.lanes.n) return false;
    const uint32_t n = net.lanes.n;
    on_first_.assign(n + 1, 0);
    on_count_.assign(n, 0);
    has_head_.assign(n, -1);
    coming_head_.assign(n, -1);
    plead_.assign(n, 0.f);
    ring_.assign(net.joints.n, 0.f);
    load_.assign(net.joints.n, 0.f);
    for (uint32_t i = 0; i < net.lanes.n; ++i)
        if (net.lanes[i].kind == Ring && net.lanes[i].joint >= 0) ring_[net.lanes[i].joint] += net.lanes[i].length;
    slow_.assign(n, 0.f);
    bay_car_.assign(net.bays.n, -1);
    goals_.clear();
    std::vector<std::pair<int, uint16_t>> kerbs;
    for (uint32_t i = 0; i < n; ++i) {
        const Lane& l = net.lanes[i];
        if (l.kind == Road && l.flags & Leaves)
            goals_.push_back({uint16_t(i), 1, (l.rank >= 4 ? 3.f : l.rank == 3 ? 1.8f : .5f)});
        const int b = int(net.bay_first[i + 1] - net.bay_first[i]);
        if (b) kerbs.push_back({b, uint16_t(i)});
    }
    edges_ = int(goals_.size());
    edge_.assign(goals_.size(), 0);
    std::sort(kerbs.begin(), kerbs.end(), [](const auto& a, const auto& b) {
        return a.first != b.first ? a.first > b.first : a.second < b.second;
    });
    for (size_t i = 0; i < kerbs.size() && goals_.size() < 110; ++i)
        goals_.push_back({kerbs[i].second, 0, float(kerbs[i].first)});
    // Town taxi ranks: lanes with Stand bays inside the city (exit == 3)
    for (uint32_t i = 0; i < n; ++i) {
        if (net.lanes[i].flags & Country) continue;
        int stands = 0;
        for (uint32_t k = net.bay_first[i]; k < net.bay_first[i + 1]; ++k)
            stands += net.bays[net.bay_of[k]].kind == Stand;
        if (stands) goals_.push_back({uint16_t(i), 3, float(stands) * 3.f});
    }
    survey();
    for (int k = 0; k < kSpare; ++k) goals_.push_back({goals_[0].lane, 0, 0.f});        // for whoever is called
    cost_.assign(size_t(goals_.size()) * n, 0xFFFF);
    for (size_t g = 0; g < goals_.size(); ++g) solve(int(g));
    service_.clear();
    for (int leg = 0; leg < 2; ++leg) leg_length_[leg].assign(net.routes.n, 0.f);
    for (uint32_t r = 0; r < net.routes.n; ++r) {
        float all = 0;
        for (int leg = 0; leg < 2; ++leg) {
            const uint16_t* c = net.chains.at + net.routes[r].lanes[leg];
            for (int k = 0; k < net.routes[r].nlanes[leg]; ++k) {
                const Lane& l = net.lanes[c[k]];
                if (k + 1 < net.routes[r].nlanes[leg] && (c[k + 1] == l.left || c[k + 1] == l.right)) continue;
                leg_length_[leg][r] += l.length;
            }
            all += leg_length_[leg][r];
        }
        const Times* book_ = nullptr;
        for (const Times& t : net.times) if (t.route == r) book_ = &t;
        if (book_) {
            for (int k = 0; k < book_->buses; ++k) service_.push_back({int8_t(r), 0, -1, 0, 0, int8_t(k)});
            continue;
        }
        const int buses = (std::max)(4, int(all / (5.f * M) / 135.f + .5f));           // frequent town service so stops never starve without bunching
        for (int k = 0; k < buses; ++k) {
            float at = all * (k + .37f * r) / buses;
            Service v{int8_t(r), 0, -1, at, 0, -1};
            while (v.at > leg_length_[v.leg][r]) { v.at -= leg_length_[v.leg][r]; v.leg ^= 1; }
            service_.push_back(v);
        }
    }
    clear();
    return true;
}
void Traffic::clear() {
    cars_.assign(size_t(set_.most), Car());
    out_.assign(size_t(set_.most), Vehicle{});
    events_.clear();
    loose_.clear();
    std::fill(bay_car_.begin(), bay_car_.end(), int16_t(-1));
    for (Service& s : service_) s.car = -1;
    near_x_ = 1e30f;
    tick_ = 0;
    awake_ = false;
    out_x_ = 1e30f;
    asks_ = 0;
    trouble_wait_ = 90;
    hers_.clear();
    stats_ = Stats{};
}
int Traffic::fresh() {
    for (size_t i = 0; i < cars_.size(); ++i)
        if (cars_[i].doing == Nothing && !cars_[i].cool) return int(i);
    return -1;
}
void Traffic::remove(int me) {
    Car& c = cars_[me];
    if (c.bay >= 0 && bay_car_[c.bay] == me) bay_car_[c.bay] = -1;
    if (c.stop >= 0 && net_->halt[c.stop].bus == me) net_->halt[c.stop].bus = -1;
    for (Service& s : service_) if (s.car == me) s.car = -1;
    c = Car();
    c.cool = .5f;                                       // the slot rests, so nobody draws one car turning into another
    out_[me].doing = Nothing;
}

// Tenths of seconds from the beginning of every lane to a goal, over the lanes as busy as they are.
void Traffic::solve(int goal) {
    const Net& n = *net_;
    uint16_t* cost = cost_.data() + size_t(goal) * n.lanes.n;
    std::fill(cost, cost + n.lanes.n, uint16_t(0xFFFF));
    const auto own = [&](uint32_t i) {
        const Lane& l = n.lanes[i];
        float t = l.length / (l.speed * .8f) + (std::min)(slow_[i], 60.f);
        if (l.control == Signal) t += 9;
        else if (l.control == Give) t += l.turn < 0 ? 6.f : 3.f;
        if (l.kind == About) t += 25;
        if (l.kind == Road && l.rank <= 1) t *= 1.5f;   // not through where people live
        return t * 10;
    };
    heap_.clear();
    const auto more = [](const std::pair<float, uint16_t>& a, const std::pair<float, uint16_t>& b) {
        return a.first > b.first;
    };
    const auto push = [&](float c, uint32_t i) {
        if (c >= 65000 || c >= cost[i]) return;
        cost[i] = uint16_t(c);
        heap_.push_back({c, uint16_t(i)});
        std::push_heap(heap_.begin(), heap_.end(), more);
    };
    push(0, goals_[goal].lane);
    while (!heap_.empty()) {
        std::pop_heap(heap_.begin(), heap_.end(), more);
        const auto t = heap_.back();
        heap_.pop_back();
        if (t.first > cost[t.second] + 1.f) continue;
        const Lane& l = n.lanes[t.second];
        for (uint32_t k = n.from_first[t.second]; k < n.from_first[t.second + 1]; ++k)
            push(t.first + own(n.from[k]), n.from[k]);
        if (l.left >= 0) push(t.first + 40, uint32_t(l.left));
        if (l.right >= 0) push(t.first + 40, uint32_t(l.right));
    }
}

float Traffic::density(const Lane& l, float hour) const {
    static const float day[][2] = {{0, .09f},    {4, .05f},     {5.5f, .15f},  {7, .7f},      {8.3f, 1.f},
                                   {9.3f, .8f},  {10.5f, .62f}, {12.7f, .75f}, {14.5f, .68f}, {16, .88f},
                                   {17.4f, 1.f}, {18.6f, .75f}, {20, .45f},    {22, .3f},     {24, .09f}};
    static const float rank[] = {.005f, .010f, .021f, .036f, .051f, .057f};
    static const float zone[Zones] = {.8f, .9f, .8f, .85f, 1.f, 1.15f, 1.15f, .8f, .85f, .7f, .7f, .8f, .8f};
    return over_day(day, 15, hour) * rank[(std::min)(int(l.rank), 5)] * zone[l.zone] / kBlock *
           (l.flags & OneWay ? .5f : 1.f);
}

int Traffic::pick_kind(float hour, uint8_t zone) {
    // Early morning milk float (04:30..07:15) and late-night police patrol (21:30..05:00), at most one of each in town.
    if (hour >= 4.5f && hour <= 7.25f && dice_.unit() < .18f) {
        bool has_milk = false;
        for (const Car& u : cars_) if (u.doing != Nothing && u.kind == MilkFloat) { has_milk = true; break; }
        if (!has_milk) return MilkFloat;
    }
    if ((hour >= 21.5f || hour < 5.f) && dice_.unit() < .09f) {
        bool has_pol = false;
        for (const Car& u : cars_) if (u.doing != Nothing && u.kind == Police) { has_pol = true; break; }
        if (!has_pol) return Police;
    }
    const bool work = hour > 7 && hour < 18,
               trade = zone == Port || zone == WorksQ || zone == Wharf || zone == Docklands;
    const float w[] = {30,
                       26,
                       8,
                       zone == City || zone == StationQ || zone == Old ? 12.f : 4.f,
                       work ? 13.f : 4.f,
                       work ? (trade ? 11.f : 5.f) : 1.f};
    float all = 0;
    for (float v : w) all += v;
    float t = dice_.unit() * all;
    for (int k = 0; k < 6; ++k) if ((t -= w[k]) < 0) return k;
    return Hatch;
}
void Traffic::dress(Car& c, int kind) {
    c.id = ids_++;
    c.kind = uint8_t(kind);
    c.seed = mix(c.id * 2654435761u ^ set_.seed);
    c.tint = paint(mix(c.seed), kind);
    c.skill = dice_.between(.86f, 1.12f);
    c.gap = dice_.between(1.05f, 1.6f);
    c.temper = dice_.unit();
}
bool Traffic::give_goal(Car& c) {
    const bool trade = c.kind == Van || c.kind == Lorry;
    const bool home = c.kind <= EstateCar && dice_.unit() < .3f, drop = trade && dice_.unit() < .45f;
    const bool rank = c.kind == Cab && dice_.unit() < .42f;
    const uint32_t n = net_->lanes.n;
    int best = -1;
    float all = 0;
    for (size_t g = 0; g < goals_.size(); ++g) {
        const Goal& q = goals_[g];
        const uint16_t cost = cost_[g * n + c.lane];
        if (cost == 0xFFFF || cost < 150 || q.weight <= 0) continue;
        float w = q.weight;
        if (q.exit == 1) { if (home || drop || rank || int(g) < edges_ && edge_[g]) continue; }
        else if (q.exit == 3) {
            if (!rank) continue;
            int room = 0;
            for (uint32_t k = net_->bay_first[q.lane]; k < net_->bay_first[q.lane + 1]; ++k)
                room += net_->bays[net_->bay_of[k]].kind == Stand && bay_car_[net_->bay_of[k]] < 0;
            for (const Car& u : cars_) room -= (u.doing == Driving && u.goal == int(g) && u.bay < 0);
            if (room <= 0) continue;
            w = float(room) * 6.f / (1 + cost * .003f);
        } else if (q.exit == 0) {
            int room = 0;
            for (uint32_t k = net_->bay_first[q.lane]; k < net_->bay_first[q.lane + 1]; ++k)
                room += bay_car_[net_->bay_of[k]] < 0;
            for (const Car& u : cars_) room -= 2 * (u.doing == Driving && u.goal == int(g) && u.bay < 0);
            if (room <= 0) continue;
            const bool loading = net_->bays[net_->bay_of[net_->bay_first[q.lane]]].kind == 1;
            if (!(home && !loading) && !(drop && loading)) continue;
            w /= 1 + cost * .004f;                       // not across the whole town to park
        } else continue;
        all += w;
        if (dice_.unit() * all < w) best = int(g);
    }
    if (best < 0)
        for (int seen = 0; seen < 2 && best < 0; ++seen)    // one that nobody looks at, if there is any
            for (int g = 0; g < edges_; ++g)
                if (edge_[size_t(g)] == seen && cost_[size_t(g) * n + c.lane] != 0xFFFF) {
                    best = g;
                    if (dice_.unit() < .2f) break;
                }
    c.goal = int16_t(best);
    return best >= 0;
}

bool Traffic::hidden(const Scene& w, float x, float z, float near_) const {
    if (!w.watched) return true;
    const float dx = x - w.ex, dz = z - w.ez, d = hypotf(dx, dz);
    if (d > w.far_) return true;
    if (d < near_) return false;
    if (dx * w.lx + dz * w.lz < w.cone * d) return true;
    return !net_->sees(w.ex, w.ez, x, z);
}

bool Traffic::unseen(const Scene& w, uint32_t lane, float s, int kind, float near_) const {
    uint32_t hint = 0;
    for (float d : {-tail_of(kind), -.5f * shapes[kind].base, 0.f, shapes[kind].front, shapes[kind].front + 2 * M}) {
        const Spot q = net_->at(lane, clampf(s + d, 0.f, net_->lanes[lane].length), hint);
        if (!hidden(w, q.x, q.z, near_)) return false;
    }
    return true;
}

// ------------------------------------------------------------------------------------------------ the way ahead
// The lane after this one on the way to the goal. swap: the way leads over the lane beside it.
uint16_t Traffic::onward(const Car& c, uint16_t lane, bool& swap) const {
    const Net& n = *net_;
    const Lane& l = n.lanes[lane];
    swap = false;
    if (c.route >= 0) {
        const Route& r = n.routes[c.route];
        const uint16_t* q = n.chains.at + r.lanes[c.leg];
        for (int k = c.chain; k + 1 < r.nlanes[c.leg]; ++k)
            if (q[k] == lane) {
                if (q[k + 1] != l.left && q[k + 1] != l.right) return q[k + 1];
                swap = true;
                return q[k + 1];
            }
        for (int k = 0; k < l.nnext; ++k)                // lost its way: anything that comes back to it
            for (int j = c.chain; j < r.nlanes[c.leg]; ++j) if (n.links[l.next + k] == q[j]) return q[j];
        return l.nnext ? n.links[l.next] : 0xFFFF;
    }
    const uint16_t* cost = cost_.data() + size_t((std::max)(int(c.goal), 0)) * n.lanes.n;
    uint16_t best = 0xFFFF;
    uint32_t least = 0xFFFFFF;
    for (int k = 0; k < l.nnext; ++k) {
        const uint16_t m = n.links[l.next + k];
        uint32_t t = cost[m];
        if (c.kind == Lorry && l.nnext > 1 && n.lanes[m].nnext) {       // not down a lane two of him cannot pass in
            const Lane& r = n.lanes[n.links[n.lanes[m].next]];
            if (r.kind == Road && r.kerb + r.over < 3.4f * kBlock) t += 500;
        }
        if (t < least) { least = t; best = m; }
    }
    if (l.kind == Road && c.kind != BusK) {
        const uint32_t own = uint32_t(l.length / (l.speed * .8f) * 10);
        for (int m : {int(l.left), int(l.right)})
            if (m >= 0 && cost[m] != 0xFFFF && uint32_t(cost[m]) + 40 < least + own) {
                least = cost[m] + 40 - (std::min)(own, uint32_t(cost[m]));
                best = uint16_t(m);
                swap = true;
            }
    }
    return best;
}
bool Traffic::leads(uint16_t a, uint16_t b) const {
    const Lane& l = net_->lanes[a];
    for (int k = 0; k < l.nnext; ++k) if (net_->links[l.next + k] == b) return true;
    return false;
}
void Traffic::plan(Car& c, int me) {
    (void)me;
    const Net& n = *net_;
    if (c.goal >= 0 && c.lane == goals_[c.goal].lane) { c.npath = 0; c.swap = false; return; }
    // What is settled stays: lanes there is leave for.
    int keep = 0;
    while (keep < c.npath && keep < 14) {
        bool mine = false;
        for (int k = 0; k < c.nclaim; ++k) mine |= c.claim[k].lane == c.path[keep];
        if (!mine) break;
        ++keep;
    }
    c.npath = uint8_t(keep);
    uint16_t at = keep ? c.path[keep - 1] : c.lane;
    float far_ = keep ? 0 : n.lanes[c.lane].length - c.s;
    if (!keep) c.swap = false;
    bool swap = false;
    while (c.npath < 14 && far_ < 95 * M) {
        uint16_t m = onward(c, at, swap);
        if (m == 0xFFFF) break;
        if (swap) {
            if (at == c.lane && !keep) {
                const float left = n.lanes[c.lane].length - c.s;
                // too late: take what this lane offers
                if (c.route < 0 && left < 9 * M + length_of(c.kind) * .5f + c.v * .6f + c.v * c.v / (2 * 1.8f * M)) {
                    const Lane& l = n.lanes[c.lane];
                    const uint16_t* cost = cost_.data() + size_t((std::max)(int(c.goal), 0)) * n.lanes.n;
                    uint32_t least = 0xFFFFFF;
                    m = 0xFFFF;
                    for (int k = 0; k < l.nnext; ++k)
                        if (cost[n.links[l.next + k]] < least) {
                            m = n.links[l.next + k];
                            least = cost[m];
                        }
                    if (m == 0xFFFF) break;
                    c.path[c.npath++] = m;
                    far_ += n.lanes[m].length;
                    at = m;
                    continue;
                }
                c.swap = true;
            }
            bool again = false;
            const uint16_t beside = m;
            m = onward(c, beside, again);
            if (m == 0xFFFF || again) break;
        }
        c.path[c.npath++] = m;
        far_ += n.lanes[m].length;
        at = m;
        if (c.goal >= 0 && m == goals_[c.goal].lane) break;
    }
}

// ------------------------------------------------------------------------------------------------ who is where
void Traffic::lists() {
    const Net& n = *net_;
    const int count = int(cars_.size());
    std::fill(on_count_.begin(), on_count_.end(), 0u);
    const auto wide = [&](const Car& c) { return c.from >= 0 && fabsf(c.side) > .28f * kBlock; };
    for (const Car& c : cars_) {
        // still in his bay
        if (c.doing == Nothing || c.doing == Parked || c.knocked || c.doing == Departing && c.u <= 0) continue;
        ++on_count_[c.lane];
        if (wide(c)) ++on_count_[c.from];
    }
    uint32_t at = 0;
    for (size_t i = 0; i < on_count_.size(); ++i) { on_first_[i] = at; at += on_count_[i]; on_count_[i] = 0; }
    on_first_[on_count_.size()] = at;
    on_.resize(at);
    const auto put = [&](uint16_t lane, int16_t car, float s, float a, float b) {
        On* q = on_.data() + on_first_[lane];
        uint32_t k = on_count_[lane]++;
        while (k && q[k - 1].s < s) { q[k] = q[k - 1]; --k; }
        // a and b are the axles; the bumpers reach further out when it stands askew.
        const Shape& f = shapes[cars_[car].kind];
        const float lean = (a - b) / f.base, x = a + lean * f.front, y = b - lean * f.rear;
        q[k] = {car, s, (std::min)(x, y), (std::max)(x, y)};
    };
    std::fill(load_.begin(), load_.end(), 0.f);
    for (const Car& c : cars_)
        if (c.doing == Driving && n.lanes[c.lane].kind != Road && n.lanes[c.lane].joint >= 0)
            load_[n.lanes[c.lane].joint] += length_of(c.kind) + 1.5f * M;
    std::fill(has_head_.begin(), has_head_.end(), -1);
    std::fill(coming_head_.begin(), coming_head_.end(), -1);
    has_.clear();
    has_next_.clear();
    coming_.clear();
    coming_next_.clear();
    for (int i = 0; i < count; ++i) {
        const Car& c = cars_[i];
        if (c.doing == Nothing || c.doing == Parked || c.knocked || c.doing == Departing && c.u <= 0) continue;
        put(c.lane, int16_t(i), c.s, c.side, c.rside);
        if (wide(c)) {
            const float hx = sinf(c.yaw), hz = cosf(c.yaw), h = shapes[c.kind].base * .5f;
            float a = 0, b = 0;
            n.nearest(uint32_t(c.from), c.x - hx * h, c.z - hz * h, b);
            const float s = n.nearest(uint32_t(c.from), c.x + hx * h, c.z + hz * h, a);
            put(uint16_t(c.from), int16_t(i), s, a, b);
        }
        for (int k = 0; k < c.nclaim; ++k) {
            has_.push_back({uint16_t(i), uint16_t(k)});
            has_next_.push_back(has_head_[c.claim[k].lane]);
            has_head_[c.claim[k].lane] = int32_t(has_.size()) - 1;
        }
        if (c.doing != Driving) continue;
        float d = n.lanes[c.lane].length - c.s;
        for (int k = 0; k < c.npath && d < 90 * M; ++k) {
            const Lane& l = n.lanes[c.path[k]];
            if (!leads(k ? c.path[k - 1] : c.lane, c.path[k])) break;       // he means to change lanes first
            bool mine = l.kind == Road;
            for (int j = 0; j < c.nclaim; ++j) mine |= c.claim[j].lane == c.path[k];
            if (!mine) {
                coming_.push_back({int16_t(i), d});
                coming_next_.push_back(coming_head_[c.path[k]]);
                coming_head_[c.path[k]] = int32_t(coming_.size()) - 1;
            }
            d += l.length;
        }
    }
    // Cars where the lanes do not expect them: over the middle of the road, or across it.
    loose_.clear();
    for (int i = 0; i < count; ++i) {
        const Car& c = cars_[i];
        if (c.doing != Driving && c.doing != Serving) continue;
        const Lane& l = n.lanes[c.lane];
        if (!c.knocked && (l.kind != Road || l.facing < 0)) continue;
        if (!c.knocked && c.side - shapes[c.kind].half > -n.middle[c.lane] - .1f * M) continue;
        const Shape& b = shapes[c.kind];
        loose_.push_back({c.x, c.z, c.yaw, c.knocked ? c.kx : sinf(c.yaw) * c.v, c.knocked ? c.kz : cosf(c.yaw) * c.v, b.half, b.base * .5f + b.front,
                          b.base * .5f + b.rear, 0, c.id});
    }
}

float Traffic::brake_for(float v, float gap, float lead, const Car& c) const {
    const float room = gap > 1 ? gap : 1.f;
    const float want = v * c.gap + v * (v - lead) / (2 * 1.93f * M);
    const float s = 1.7f * M + (want > 0 ? want : 0);
    const float q = s / room;
    return kPull * (1 - q * q);
}
namespace {
float stop_in(float v, float gap) {                         // comfortably at a line
    if (gap <= 0) return -kHard;
    const float s = .30f * M + v * .3f + v * v / (2 * 1.93f * M), q = s / (std::max)(gap, 1.f);
    return kPull * (1 - q * q);
}
float glide_to(float v, float d, float firm = 1.1f) {       // exactly onto a point
    const float want = d > 0 ? sqrtf(2 * firm * M * d) : 0.f;
    return clampf((want - v) * 3.f, -kHard, 1.2f * M);
}
// Down in good time to the speed at which glide_to() takes over, `from` before the point: he knows where he wants to stand.
float slow_for(float v, float d, float from) {
    const float want = sqrtf(2 * 1.1f * M * from + 2 * 1.7f * M * (std::max)(0.f, d - from));
    return v > want ? clampf((want - v) * 2.f, -3 * M, 0.f) : kFar;
}
}

// Is there room for one more behind whatever is on a lane, and whoever already has leave to go there?
float Traffic::room_beyond(int me, uint16_t lane, float need) const {
    const Net& n = *net_;
    const Lane& l = n.lanes[lane];
    float room = on_count_[lane] ? kFar : (l.flags & Leaves ? kFar : l.length + need);
    for (uint32_t k = 0; k < on_count_[lane]; ++k) {
        const On& o = on_[on_first_[lane] + k];
        if (o.car == me) continue;
        const Car& c = cars_[o.car];
        room = (std::min)(room, o.s - tail_of(c.kind) + (c.v > 2 * M ? c.v * 1.6f : 0.f));
    }
    for (uint32_t k = n.from_first[lane]; k < n.from_first[lane + 1]; ++k)
        for (int32_t h = has_head_[n.from[k]]; h >= 0; h = has_next_[h]) {
            if (has_[h].first == me) continue;
            const Car& c = cars_[has_[h].first];
            if (c.claim[has_[h].second].at < n.lanes[n.from[k]].length) room -= length_of(c.kind) + 1.5f * M;
        }
    return room;
}

// Leave to pass the line into path[k]. hold: not all the way, but as far as the middle.
bool Traffic::may_go(Car& c, int me, int k, float line, float& hold) {
    const Net& n = *net_;
    const uint16_t lane = c.path[k];
    const Lane& l = n.lanes[lane];
    const Shape& b = shapes[c.kind];
    hold = 0;
    const float body = length_of(c.kind), pull = b.pull * (c.waited > 8 ? 1.15f : 1.f);
    if (l.control == Signal && !c.blue) {
        const Aspect a = n.aspect(l.joint, l.stage);
        c.why = AtLights;
        c.whom = -1;
        net_->lamps[l.joint].calls |= uint8_t(1u << l.stage);
        if (a == Red || a == RedAmber) return false;
        if (a == Amber && (line > c.v * c.v / (2 * 3.f * M) || c.v < .6f * M && line > -1.2f * M)) return false;      // who stands does not set off at amber
    }
    if (l.kind == About) {
        c.why = NoRoom;
        for (int32_t h = has_head_[lane]; h >= 0; h = has_next_[h]) if (has_[h].first != me) return false;
        const uint16_t out = c.npath > k + 1 ? c.path[k + 1] : n.links[l.next];
        return room_beyond(me, out, 0) > body + 2 * M;
    }
    // A ring that is full locks itself: nobody can leave it for those who are still on their way round.
    if (c.npath > k + 1 && n.lanes[c.path[k + 1]].kind == Ring && !c.blue &&
        load_[l.joint] + body + 1.5f * M > .56f * ring_[l.joint]) {
        c.why = NoRoom;
        c.whom = -1;
        return false;
    }
    // Room on the far side, and nobody on foot where the car would have to wait across the junction.
    float along = 0;
    for (int j = k; j < c.npath; ++j) {
        const Lane& q = n.lanes[c.path[j]];
        if (q.kind == Road) {
            const float need = (std::min)(body + 1.6f * M, q.length - .3f * M);
            if (!(c.blue && c.still > 2.5f) && room_beyond(me, c.path[j], need) < need) {        // (a siren does not wait for the queue beyond to clear: they make way for it)
                plead_[lane] = (std::max)(plead_[lane], c.waited - 4);
                c.why = NoRoom;
                c.whom = on_count_[c.path[j]] ? on_[on_first_[c.path[j]] + on_count_[c.path[j]] - 1].car : int16_t(-1);
                return false;
            }
            break;
        }
        for (int i = 0; i < q.ncross; ++i) {
            const Cover& v = n.covers[n.cover_of[q.cross + i]];
            const int xi = n.cover_cross[n.cover_of[q.cross + i]];
            const Crossing& x = n.crossings[xi];
            const CrossBoard& w = n.cross[xi];
            if (along + v.s0 > 45 * M) continue;
            const float span = x.left + x.right, lo = (x.left - v.c1 - b.half - .6f * M) / span,
                        hi = (x.left - v.c0 + b.half + .6f * M) / span;
            const int i0 = int(clampf(lo * 32, 0.f, 31.f)), i1 = int(clampf(hi * 32, 0.f, 31.f));
            const bool there = (w.on & (i1 >= 31 ? 0xFFFFFFFFu : (1u << (i1 + 1)) - 1) & ~((1u << i0) - 1)) != 0,
                       wait = x.kind == ZebraX && w.waiting && w.relief <= 0;
            if ((there || wait) && !(x.kind == LightsX && !w.on)) {
                // Those who will be over by the time he gets there do not matter.
                if (there && time_for(line + along + v.s0, c.v, pull, 7 * M) > 6.f) continue;
                c.why = People;
                c.whom = c.walked = int16_t(xi);
                net_->cross[xi].held = (std::max)(net_->cross[xi].held, c.waited);
                return false;
            }
        }
        along += q.length;
    }
    const float top = (std::max)(l.speed * .55f, 5.f * M);
    const float margin = c.blue ? .65f
                                : (1.3f - .9f * clampf(c.waited / 20.f, 0.f, 1.f)) * (1.4f - .5f * c.temper) +
                                      (c.kind >= Lorry && c.kind <= BusK ? .3f : 0.f);
    bool wait_inside = false;
    for (int i = 0; i < l.nconf; ++i) {
        const Conflict& q = n.conflicts[l.conf + i];
        if (q.how & 4) continue;                            // the one in front: keeping one's distance is enough
        const Lane& o = n.lanes[q.other];
        const float in = time_for(line + q.a0, c.v, pull, top);
        const float out =
            time_for(line + (q.how & 8 ? l.length + b.front : q.a1 + body), c.v, pull, top) + (q.how & 8 ? .7f : 0.f);
        bool bad = false;
        for (int32_t h = has_head_[q.other]; h >= 0 && !bad; h = has_next_[h]) {
            if (has_[h].first == me) continue;
            const Car& u = cars_[has_[h].first];
            const Claim& m = u.claim[has_[h].second];
            const float tail = m.at - tail_of(u.kind);
            if (tail > q.b1) continue;
            if (u.holding && q.b0 > o.hold - 60) continue;  // he waits for me
            const float gone = time_for(q.b1 - tail, u.v, 1.4f * M, 6.5f * M);
            if (q.how & 8 && gone < in + .9f) continue;     // I fall in behind him
            if (gone + .25f < in) continue;
            const float comes =
                time_for(q.b0 - m.at - shapes[u.kind].front, u.v, 1.4f * M, (std::max)(o.speed * .9f, 5 * M));
            if (q.yields == 1 && out + margin < comes) continue;
            bad = true;
            c.why = InJunction;
            c.whom = int16_t(has_[h].first);
        }
        if (!bad && q.yields == 1) {
            const Aspect a = o.control == Signal ? n.aspect(o.joint, o.stage) : Green;
            if (a == Green || a == Amber)
                for (int32_t h = coming_head_[q.other]; h >= 0 && !bad; h = coming_next_[h]) {
                    const Car& u = cars_[coming_[h].car];
                    if (coming_[h].car == me || u.blocked && u.v < .6f * M || u.why == Politeness) continue;
                    const float d = coming_[h].d + q.b0 - shapes[u.kind].front;
                    if (a == Amber && d > u.v * u.v / (2 * 3.f * M) + 2 * M) continue;
                    const float comes = time_for(d, u.v, 1.5f * M, (std::max)(o.speed, u.v));
                    if (out + margin < comes) continue;
                    if (time_for(d + q.b1 - q.b0 + length_of(u.kind), u.v, 1.5f * M, o.speed) + .3f < in) continue;
                    bad = true;
                    c.why = NoGap;
                    c.whom = coming_[h].car;
                }
            if (bad) plead_[lane] = (std::max)(plead_[lane], c.blue ? 90.f : c.calm ? 60.f : c.waited);      // whoever hears a siren and can stop lets it out
        }
        if (!bad) continue;
        if (l.hold > 0 && q.yields == 1 && q.a0 > l.hold && !c.blue) {
            bool fits = true;                               // not with his tail among the people
            for (int k2 = 0; k2 < l.ncross; ++k2)
                fits &= n.covers[n.cover_of[l.cross + k2]].s1 + .3f * M < l.hold - body ||
                        n.covers[n.cover_of[l.cross + k2]].s0 > l.hold;
            if (fits) { wait_inside = true; continue; }
        }
        return false;
    }
    if (wait_inside) {
        for (int32_t h = has_head_[lane]; h >= 0; h = has_next_[h])
            if (has_[h].first != me && cars_[has_[h].first].holding) return false;
        hold = l.hold;
        c.why = NoGap;
        return true;
    }
    // Whoever has right of way lets somebody in now and then, when it costs him nothing.
    if (!c.blue && c.polite < 9 && line > .5f * M)
        for (int i = 0; i < l.nconf; ++i) {
            const Conflict& q = n.conflicts[l.conf + i];
            const float asks = plead_[q.other];
            if (q.yields == 2 &&
                (c.v < 4 * M && asks > 8 + 10 * c.temper || asks > 25 && line > c.v * c.v / (2 * 1.9f * M) + 3 * M)) {
                c.polite += kStep;
                c.why = Politeness;
                return false;
            }
        }
    return true;
}

bool Traffic::facing_clear(const Car& c, float need, float time) const {
    const Net& n = *net_;
    const Lane& l = n.lanes[c.lane];
    if (l.facing < 0) return true;
    if (l.length - c.s < need + 3 * M) return false;
    const Lane& f = n.lanes[l.facing];
    const float here = f.length * (1 - c.s / l.length);
    for (uint32_t k = 0; k < on_count_[l.facing]; ++k) {
        const On& o = on_[on_first_[l.facing] + k];
        const Car& u = cars_[o.car];
        const float d = here - o.s;                          // how far he still is
        if (d < -length_of(u.kind) - 2 * M) continue;
        if (d < need + (std::max)(u.v, 3 * M) * time + 6 * M) return false;
    }
    if (here < need + 9 * M * time + 6 * M)                  // from round the corner
        for (uint32_t k = n.from_first[l.facing]; k < n.from_first[l.facing + 1]; ++k)
            if (has_head_[n.from[k]] >= 0) return false;
    for (const Obstacle& o : loose_) if (o.id != c.id && hypotf(o.x - c.x, o.z - c.z) < need + 20 * M) return false;
    return true;
}

// The nearest thing in the way: distance from the front bumper, how fast it moves along, and what it leaves free.
float Traffic::obstacle_ahead(Car& c, int me, const Scene& w, float look, float side, float& lead, float& left,
                              float& right, uint8_t& person) {
    (void)me;
    const Shape& b = shapes[c.kind];
    float best = kFar;
    const Net& n = *net_;
    const auto test = [&](const Obstacle& o, bool player) {
        const float dx = o.x - c.x, dz = o.z - c.z, reach = o.front + o.rear + o.half;
        if (dx * dx + dz * dz > (look + reach + 4 * M) * (look + reach + 4 * M) || o.id == c.id && !player) return;
        const float mid = (o.front - o.rear) * .5f, len = (o.front + o.rear) * .5f, os = sinf(o.yaw), oc = cosf(o.yaw);
        // Whoever stands at his flank already is no reason to wait: straight on he leaves them where they are.
        bool flank = false;
        {
            const float hx = sinf(c.yaw), hz = cosf(c.yaw), lon = dx * hx + dz * hz, lat = dz * hx - dx * hz,
                        cs = fabsf(hx * os + hz * oc), sn = fabsf(hx * oc - hz * os);
            const float width = sn * len + cs * o.half;
            flank = lon < b.base * .5f + b.front - .1f * M && fabsf(lat) > width + b.half + .04f * M;
            // Walking the future axle path misses the rear wheel of a
            // rider travelling at nearly our own speed. Keep the current
            // headway too, especially as the rider slows at a junction.
            if (o.person == Rider && lon > 0 && !flank && fabsf(lat) < width + b.half + .48f * M) {
                const float gap = lon - b.base * .5f - b.front - cs * len - sn * o.half;
                if (gap < best && gap < look) {
                    best = gap;
                    lead = o.vx * hx + o.vz * hz;
                    left = c.side + lat + width;
                    right = c.side + lat - width;
                    person = Rider;
                }
            }
        }
        // Walk along the way: where the front axle will be, and whether the thing will be there too.
        uint32_t hint = c.hint;
        int k = -1;
        float s = c.s, end = n.lanes[c.lane].length;
        uint16_t lane = c.lane;
        for (float d = 0; d < look; d += .8f * M) {
            while (s > end) {
                if (++k >= c.npath) return;
                s -= end;
                lane = c.path[k];
                end = n.lanes[lane].length;
                hint = 0;
            }
            const Spot q = n.at(lane, s, hint);
            const float t = clampf(d / (std::max)(c.v, 2.5f * M), 0.f, 2.5f);
            const float hx = sinf(q.yaw), hz = cosf(q.yaw);
            const float px = o.x + os * mid + o.vx * t - q.x, pz = o.z + oc * mid + o.vz * t - q.z;
            const float lon = px * hx + pz * hz, lat = -px * hz + pz * hx;      // lat: to the left
            const float cs = fabsf(hx * os + hz * oc), sn = fabsf(hx * oc - hz * os);
            const float wl = cs * len + sn * o.half, ww = sn * len + cs * o.half;
            if (fabsf(lon) < wl + .5f * M && fabsf(lat - side) < ww + b.half +
                                                                     (flank      ? .02f
                                                                      : o.person ? .35f
                                                                                 : .22f) *
                                                                         M) {
                const float gap = d + lon - wl - b.front;
                if (gap + b.front + tail_of(c.kind) < 0) return;
                if (gap < best) {
                    best = gap;
                    lead = o.vx * hx + o.vz * hz;
                    left = lat + ww;
                    right = lat - ww;
                    person = o.person;
                }
                return;
            }
            s += .8f * M;
        }
    };
    for (int i = 0; i < w.count; ++i) test(w.things[i], i == 0);
    for (const Obstacle& o : loose_) test(o, false);
    return best;
}

// ------------------------------------------------------------------------------------------------ a driver's mind
void Traffic::think(Car& c, int me, const Scene& w) {
    Net& n = *net_;
    const Lane& l = n.lanes[c.lane];
    const Shape& b = shapes[c.kind];
    const float front = b.front, tail = tail_of(c.kind);
    const bool hurry = c.blue || c.scared > 0;
    float top = (std::min)(l.speed * c.skill *
                               (c.blue         ? 1.35f
                                : c.scared > 0 ? 1.3f
                                               : 1.f),
                           b.top) *
                (1 - .12f * w.rain - .4f * w.snow);
    // Uphill the heavy ones drop a gear or three, and downhill too.
    if (l.flags & Country) {
        const float weak = c.kind == MilkFloat || c.kind == Tractor ? 3.f : c.kind == Lorry || c.kind == BusK || c.kind == Coach || c.kind == Wrecker ? 6.5f : 1.6f;
        top *= 1 - clampf(weak * (fabsf(c.now.pitch) - .015f), 0.f, .6f);
    }
    if (c.flat) top = (std::min)(top, 2.4f*M); // GUNS
    if (c.over) passing(c, top);
    const float own = top;
    if (c.over) top = (std::min)(top * 1.12f, b.top);
    top = (std::min)(top, n.pace_at(c.lane, c.s, c.hint) * (hurry ? 1.15f : 1.f));
    c.brake = false;
    const uint8_t was_why = c.why;
    c.why = Nobody;
    c.whom = -1;
    float a = c.v <= top ? kPull * b.pull / kPull * (1 - powf(c.v / (std::max)(top, 1.f), 4))
                         : clampf((top - c.v) * 1.6f, -2.8f * M, 0.f);
    bool stuck_at_line = false, blocked = false;
    const float look = c.v * 3.6f + 26 * M;

    float want = (c.seed % 97 / 96.f - .5f) * .12f * kBlock;               // nobody drives exactly in the middle
    if (l.kind != Road) want *= .3f;
    float free_right = -(std::max)(0.f, l.over - b.half - .12f * M),
          free_left = (std::max)(0.f, l.kerb - b.half - .1f * M);

    // An ambulance behind: to the kerb, and slowly.
    if (!c.blue)
        for (const Car& u : cars_) {
            if (!u.blue || u.doing != Driving) continue;
            const float dx = c.x - u.x, dz = c.z - u.z, d2 = dx * dx + dz * dz;
            if (d2 > 60 * M * 60 * M) continue;
            const float d = sqrtf(d2), before = dx * sinf(u.yaw) + dz * cosf(u.yaw);
            bool mine = u.lane == c.lane && u.s < c.s || l.facing >= 0 && u.lane == l.facing && before > 0;
            for (int k = 0; k < u.npath && !mine; ++k)
                mine =
                    u.path[k] == c.lane || l.left >= 0 && u.path[k] == l.left || l.right >= 0 && u.path[k] == l.right;
            mine |= l.left == int(u.lane) && before > 0 || l.right == int(u.lane) && before > 0;
            if (!mine || l.kind != Road) continue;
            // To the kerb; on a broad road the lane by the middle goes the other way, and leaves an alley.
            want = l.left >= 0 && l.facing >= 0 ? (std::max)(free_right, b.half + .15f * M - n.middle[c.lane])
                                                : (std::min)(free_left, .62f * kBlock);
            // Not a stop before he is out of the way: a car only goes sideways while it rolls.
            // And who only plugs a short piece of road, or sees that it cannot get past him, drives on.
            // If the siren is down to a walk behind them it cannot: they go before it, all of them, until it can. (To stop again as soon as it rolled
            // made the two of them creep a whole street like that.) Nor does anybody stop just behind a junction while it is still in there.
            if (d < 40 * M && before > 0 && u.v < 2.5f * M && (u.why == Follows || u.why == InJunction || u.why == NoRoom)) c.leads = 150;
            const float slow = c.leads > 0 ? 5.5f * M : d >= 26 * M || u.waited > 2.5f || u.still > 2 || l.length < 22 * M || u.lane != c.lane && c.s < tail + 16 * M ? 5 * M
                               : fabsf(c.side - want) > .5f * M || fabsf(c.rside - want) > .8f * M ? 2.4f * M
                                                                                                   : 0.f;
            a = (std::min)(a, clampf((slow - c.v) * 1.2f, -2.5f * M, kPull));
            c.calm = 60;
            c.why = ForSirens;
        }

    // looking for a gap
    if (c.swap && l.kind == Road && l.length - c.s < 40 * M)
        a = (std::min)(a, clampf((3.8f * M - c.v) * 1.2f, -2 * M, kPull));
    // ---- the one in front, and whoever stands at the kerb
    float leader = kFar, lead_v = 0;
    int lead = -1;
    float squeeze_left = -kFar, squeeze = kFar;                 // side needed to get past things at the left
    float pass_end = 0;
    float low = -kFar, high = kFar;
    const auto gap_of = [&](float rear) { return rear - c.s - front; };
    // one on my lane, base: distance from me to that lane's zero
    const auto beside = [&](const On& o, float base) {
        const Car& u = cars_[o.car];
        if (o.car == me) return false;
        const float at = base + o.s, rear = at - tail_of(u.kind), nose = at + shapes[u.kind].front;
        const float need = b.half + shapes[u.kind].half + kNear;
        if (nose < c.s - tail - .3f * M) return false;
        if (rear < c.s + front + .4f * M && base == 0) {        // alongside: nobody leans on anybody
            const float mid = (o.lo + o.hi) * .5f;
            if (mid > c.side) high = (std::min)(high, (std::max)(o.lo - need + .1f * M, (std::min)(c.side, c.rside)));
            else low = (std::max)(low, (std::min)(o.hi + need - .1f * M, (std::max)(c.side, c.rside)));
            if (u.doing == Driving && at >= c.s && (u.from >= 0 || c.from >= 0) &&
                gap_of(rear) + front + .5f * tail < 0)
                a = (std::min)(a, clampf(((std::max)(u.v - 1.5f * M, 0.f) - c.v) * 1.5f, -2.5f * M, kPull));
        }
        if (at < c.s && u.doing != Serving && u.doing != Arriving && u.doing != Departing) return false;
        float back = rear;
        if (u.doing == Driving && u.bay >= 0 && n.bays[u.bay].kind == 0) {       // he is going to reverse into that gap
            const float gate = base + n.bays[u.bay].s - shapes[u.kind].rear - 1.1f * M;
            if (gate < back) back = gate;
        } else if (u.doing == Arriving) {
            const float gate = base + n.bays[u.bay].s - shapes[u.kind].rear - .8f * M;
            if (gate > c.s + front) back = gate;
        }
        const float gap = back - c.s - front;
        if (gap > look) return true;
        if (c.over && u.id == c.over) {                         // out and past him; meanwhile not into his boot
            const float s = o.lo - need - .15f * M, still = (std::max)(c.side, c.rside) - s;
            squeeze = (std::min)(squeeze, s);
            pass_end = nose;
            if (still > .35f * M && gap > -.3f * M) a = (std::min)(a, brake_for(c.v, gap + 5 * M, u.v + 2.4f * M, c));
            return false;
        }
        const bool standing = u.doing == Serving || c.blue && u.v < 6 * M;
        // Would he brush against anybody in the lane beside his?
        const auto side_free = [&](float s, float until) {
            for (int e = 0; e < 2; ++e) {
                const int m = e ? l.right : l.left;
                if (m < 0) continue;
                const float shift = e ? -n.apart[c.lane] : n.apart[c.lane];
                for (uint32_t k = 0; k < on_count_[m]; ++k) {
                    const On& q = on_[on_first_[m] + k];
                    const Car& v = cars_[q.car];
                    if (q.car == me || q.s + shapes[v.kind].front < c.s - tail || q.s - tail_of(v.kind) > until)
                        continue;
                    const float room = b.half + shapes[v.kind].half + .2f * M;
                    if (q.lo + shift - room < s && s < q.hi + shift + room) return false;
                }
            }
            return true;
        };
        if (standing && c.blue && o.hi < .2f * kBlock && o.lo - need < (std::max)(c.side, c.rside) - .1f * M) {        // he made way to the right: past on the left, unless one is past him on the right already
            const float s = o.hi + need;
            if (s <= free_left && side_free(s, nose + 2 * M)) {
                squeeze_left = (std::max)(squeeze_left, s);
                const float still = s - (std::min)(c.side, c.rside);
                if (still < .3f * M || still / (c.v < 4 * M ? .5f : .2f) < gap - .4f * M ||
                    still < .75f * M && c.v < 2 * M) {
                    a = (std::min)(a, clampf(((still < .3f * M ? 7.f : 1.5f) * M - c.v) * 1.5f, -2 * M, kPull));
                    return false;
                }
                if (c.v < .2f * M && c.still > 2.5f) c.shunt = (std::max)(c.shunt, 1.f);
            }
        }
        if (standing && side_free(o.lo - need, nose + 2 * M)) {         // past him, if there is room
            const float s = o.lo - need;
            if (s >= free_right && o.hi > -.2f * kBlock) {
                const float mid = -n.middle[c.lane] + b.half + .08f * M;
                const float path = nose - c.s + tail;
                if (s >= mid || c.bypass || facing_clear(c, path + 3 * M, path / ((c.blue ? 6.f : 3.5f) * M))) {
                    if (s < mid) { c.bypass = true; c.pass = 1.2f; }
                    squeeze = (std::min)(squeeze, s);
                    pass_end = nose;
                    const float still = (std::max)(c.side, c.rside) - s;
                    if (still < .3f * M || still / (c.v < 4 * M ? .5f : .2f) < gap - .4f * M) {
                        a = (std::min)(a, clampf((4.5f * M * (c.blue ? 1.6f : 1.f) - c.v) * 1.5f, -2 * M, kPull));
                        return false;
                    }
                    if (still < .75f * M && c.v < 2 * M) {          // a hand's breadth: slowly
                        a = (std::min)(a, clampf((.7f * M - c.v) * 1.5f, -2 * M, kPull));
                        return false;
                    }
                    if (c.v < .2f * M && c.still > 2.5f) c.shunt = (std::max)(c.shunt, 1.f);
                }
            }
        }
        const float lean = (c.side - c.rside) / b.base, m0 = c.side + lean * front, m1 = c.rside - lean * b.rear;
        const float mlo = (std::min)((std::min)(m0, m1), want), mhi = (std::max)((std::max)(m0, m1), want);
        if ((o.lo - mhi > need - .1f * M || mlo - o.hi > need - .1f * M) && u.doing == Driving) return false;
        if (gap + front + .5f * tail < 0) return false;
        if (gap < leader) {
            // With the bell on he stays back from one who hardly moves: from right behind him there is no way round him.
            const float back_ = c.blue && base == 0 && u.v < 3 * M ? 4.5f * M * (1 - u.v / (3 * M)) : 0.f;
            leader = back_ > 0 ? (std::max)(gap - back_, (std::min)(gap, .9f * M)) : gap;
            lead_v = u.doing == Driving ? u.v : 0;
            lead = o.car;
        }
        return true;
    };
    for (int k = int(on_count_[c.lane]) - 1; k >= 0; --k)
        if (beside(on_[on_first_[c.lane] + k], 0) && leader < kFar &&
            on_[on_first_[c.lane] + k].s - c.s > front + 9 * M)
            break;
    // Between two lanes he minds the one he comes from as well.
    if (c.from >= 0)
        for (uint32_t k = 0; k < on_count_[c.from]; ++k) {
            const On& i = on_[on_first_[c.from] + k];
            if (i.car != me) continue;
            for (uint32_t j = 0; j < k; ++j) {
                const On& o = on_[on_first_[c.from] + j];
                const Car& u = cars_[o.car];
                const float need = b.half + shapes[u.kind].half + .2f * M;
                if (o.lo - i.hi > need || i.lo - o.hi > need) continue;
                const float gap = o.s - tail_of(u.kind) - i.s - front;
                if (gap + front + .5f * tail > 0 && gap < leader) { leader = gap; lead_v = u.v; lead = o.car; }
            }
            break;
        }
    // Somebody who left my lane by another turn, his tail still in it.
    const auto forks = [&](uint16_t lane, float base, float my) {
        const Lane& q = n.lanes[lane];
        for (int i = 0; i < q.nconf; ++i) {
            const Conflict& f = n.conflicts[q.conf + i];
            if (!(f.how & 4)) continue;
            for (int32_t h = has_head_[f.other]; h >= 0; h = has_next_[h]) {
                if (has_[h].first == me) continue;
                const Car& u = cars_[has_[h].first];
                const float at = u.claim[has_[h].second].at, rear = at - tail_of(u.kind);
                if (at < 0 || rear > f.b1 || at <= my) continue;
                // The two bends are not equally long and he stands aslant: it is the corners of his tail that count.
                const Shape& his = shapes[u.kind];
                const float s = clampf(rear * f.a1 / (std::max)(f.b1, 1.f), 0.f, q.length), sn = sinf(u.now.yaw), cs = cosf(u.now.yaw), back = his.base * .5f + his.rear;
                uint32_t hint = 0;
                const Spot p = n.at(lane, s, hint);
                const float ex = sinf(p.yaw), ez = cosf(p.yaw);
                float to = rear;
                for (const float w_ : {-his.half, his.half}) {
                    const float x = u.now.x - sn * back + cs * w_ - p.x, z = u.now.z - cs * back - sn * w_ - p.z;
                    if (fabsf(x * ez - z * ex) < b.half + .2f * M) to = (std::min)(to, s + x * ex + z * ez);
                }
                const float gap = base + to - c.s - front;
                if (gap + front + .5f * tail > 0 && gap < leader) { leader = gap; lead_v = u.v; lead = has_[h].first; }
            }
        }
    };
    if (l.kind != Road) forks(c.lane, 0, c.s);
    float base = l.length;
    for (int k = 0; k < c.npath && leader == kFar && base - c.s < look; ++k) {
        const uint16_t m = c.path[k];
        if (n.lanes[m].kind != Road) forks(m, base, base > 0 ? c.s - base : c.s);
        for (int j = int(on_count_[m]) - 1; j >= 0; --j)
            if (beside(on_[on_first_[m] + j], base) && leader < kFar) break;
        base += n.lanes[m].length;
    }
    // Behind a slow one with the road free before him: past, if he is the man for it.
    if (!c.over && lead >= 0 && l.kind == Road && l.facing >= 0 && l.flags & Country && c.route < 0 && !c.trouble && c.kind != Tractor && c.kind != MilkFloat && cars_[lead].lane == c.lane) {
        const Car& u = cars_[lead];
        const float mine_ = (std::min)(own, n.pace_at(c.lane, c.s, c.hint));
        if (u.doing == Driving && u.v > 1.5f * M && u.v < mine_ * .74f && leader < c.v * 1.4f + 16 * M && !c.blocked) c.tail += kStep;
        else c.tail = (std::max)(c.tail - kStep, (std::min)(c.tail, 0.f));
        if (c.tail > 1.5f + 5 * (1 - c.temper) && leader > 5 * M && (tick_ + uint32_t(me)) % 8 == 0 && may_pass(c, u, leader, own, w)) {
            c.over = u.id;
            c.tail = 0;
            leader = kFar;
            lead = -1;
        }
    } else if (lead < 0) c.tail = 0;
    if (leader < look) {
        const float q = brake_for(c.v, leader, lead_v, c);
        if (q < a) { a = q; blocked = lead_v < 1 * M; c.why = Follows; c.whom = int16_t(lead); }
    }

    // ---- the end of the way as far as he has thought: there may be lights at it, or the kerb he looks for
    {
        const uint16_t last = c.npath ? c.path[c.npath - 1] : c.lane;
        if (!(n.lanes[last].flags & Leaves) || looked_at(last)) {
            float end = l.length;
            for (int k = 0; k < c.npath; ++k) end += n.lanes[c.path[k]].length;
            const float left = end - c.s - front - (n.lanes[last].flags & Leaves ? 2.4f : .8f) * M, ok = left > 0 ? sqrtf(2 * (c.blue ? 3.8f : 2.8f) * M * left) : 0;
            if (c.v > ok) a = (std::min)(a, clampf((ok - c.v) * 2.5f, -4 * M, 0.f));
        }
    }
    // ---- bends, lines and people ahead
    base = l.length;
    const float ease_ = 1.7f * M;
    bool asked = false;
    if (c.goal >= 0 && !c.npath && l.flags & Leaves) base = kFar;
    for (int k = 0; k < c.npath && base - c.s < look; ++k) {
        const Lane& q = n.lanes[c.path[k]];
        const float d = base - c.s, slow = n.pace[q.first] * (hurry ? 1.15f : 1.f);
        const float v0 = sqrtf(slow * slow + 2 * ease_ * (std::max)(0.f, d));
        if (c.v > v0) a = (std::min)(a, clampf((v0 - c.v) * 2.f, -3 * M, 0.f));
        int mine = -1;
        for (int i = 0; i < c.nclaim; ++i) if (c.claim[i].lane == c.path[k]) mine = i;
        if (mine >= 0 && !k && c.v < .2f * M && c.still > .7f && !c.holding && q.kind == Turn) {
            // He had leave and did not use it, for somebody on foot: meanwhile others have gone by him. Ask again.
            float first = kFar;
            for (int i = 0; i < q.nconf; ++i)
                if (!(n.conflicts[q.conf + i].how & 4)) first = (std::min)(first, n.conflicts[q.conf + i].a0);
            if (c.claim[mine].at + front < first - .2f * M) { c.nclaim = uint8_t(mine); mine = -1; }
        }
        if (mine >= 0 && q.control == Signal && !c.blue) {      // held up on his way to the line, and it has changed: he can still stop
            const Aspect s = n.aspect(q.joint, q.stage);
            const float line = d - front;
            if (s != Green && (line > .15f * M && line > c.v * c.v / (2 * (s == Amber ? 3.f : 3.8f) * M) || c.v < .6f * M && line > -1.2f * M)) {      // or he stands with his nose on it
                c.nclaim = uint8_t(mine);
                c.holding = false;
                mine = -1;
            }
        }
        if (q.kind != Road && mine < 0 && !asked) {
            const float line = d - front, need = c.v * c.v / (2 * 1.8f * M) + c.v * .7f + 4 * M;
            const bool queue = lead >= 0 && leader + front < d;     // not before the one in front
            // Nor does he ask for it when he stops before it.
            const bool stays = !k && (c.stop >= 0 && n.stops[c.stop].lane == c.lane && n.stops[c.stop].s > c.s - 1 * M || c.bay >= 0 && n.bays[c.bay].lane == c.lane ||
                                      c.post >= 0 && c.goal >= 0 && goals_[size_t(c.goal)].lane == c.lane);
            if (stays) {
                a = (std::min)(a, stop_in(c.v, line));
                asked = true;
            } else if (line < need && !queue) {
                float hold = 0;
                const bool ring = q.kind == Ring || k && n.lanes[c.path[k - 1]].kind == Ring || l.kind == Ring;
                const bool swapping = !leads(k ? c.path[k - 1] : c.lane, c.path[k]);        // into the right lane first
                const uint8_t why = c.why;
                const bool ok = !swapping && (ring || c.nclaim < 13 && may_go(c, me, k, line, hold));
                if (ok && c.nclaim < 14) {
                    c.claim[c.nclaim] = {c.path[k], -d, seq_++};
                    has_.push_back({uint16_t(me), c.nclaim});
                    has_next_.push_back(has_head_[c.path[k]]);
                    has_head_[c.path[k]] = int32_t(has_.size()) - 1;
                    mine = c.nclaim++;
                    c.why = why;
                    if (q.control == Signal) n.lamps[q.joint].quiet = 0;
                    c.holding = hold > 0;
                    c.waited = c.polite = 0;
                    c.walked = -1;
                } else {
                    const float q2 = stop_in(c.v, q.kind == About ? line - 7 * M : line);
                    if (swapping) c.why = WrongLane;
                    if (q2 < a) a = q2; else c.why = why;
                    stuck_at_line = line < 6 * M;
                    blocked = true;
                    asked = true;
                }
            } else {
                // The one in front slips through at amber: he does not.
                if (queue && line < need && q.control == Signal && !c.blue && n.aspect(q.joint, q.stage) != Green && line > c.v * c.v / (2 * 3.f * M)) {
                    const float q2 = stop_in(c.v, line);
                    if (q2 < a) { a = q2; c.why = AtLights; c.whom = -1; }
                }
                asked = true;
            }
        }
        base += q.length;
        if (asked) break;
    }
    // ---- inside the junction: after whoever crossed the line first
    for (int i = 0; i < c.nclaim; ++i) {
        const Lane& q = n.lanes[c.claim[i].lane];
        const float nose = c.claim[i].at + front;
        if (was_why == People && c.v < .3f * M && c.still > .5f && !c.holding && q.kind == Turn) {
            // He stands for people before the others' ways: those who came meanwhile go first, he takes a new number.
            float first = kFar;
            for (int j = 0; j < q.nconf; ++j)
                if (!(n.conflicts[q.conf + j].how & 4)) first = (std::min)(first, n.conflicts[q.conf + j].a0);
            if (nose < first) c.claim[i].seq = seq_++;
        }
        const Claim me_ = c.claim[i];
        // on the way to his place in the middle: what lies before it
        bool only_before = false;
        if (c.holding && q.hold > 0) {
            float hold = 0;
            // Asked again every step, as if from the line.
            c.holding = false;
            bool free = true;
            for (int j = 0; j < q.nconf && free; ++j) {
                const Conflict& f = n.conflicts[q.conf + j];
                if (f.how & 4 || f.a0 < q.hold) continue;
                const Lane& o = n.lanes[f.other];
                const float in = time_for(f.a0 - nose, c.v, b.pull, 6 * M),
                            out = time_for(f.a1 + tail - me_.at, c.v, b.pull, 6 * M);
                for (int32_t h = has_head_[f.other]; h >= 0 && free; h = has_next_[h]) {
                    if (has_[h].first == me) continue;
                    const Car& u = cars_[has_[h].first];
                    const Claim& m = u.claim[has_[h].second];
                    const float rear = m.at - tail_of(u.kind);
                    if (rear > f.b1 || u.holding) continue;
                    if (time_for(f.b1 - rear, u.v, 1.4f * M, 7 * M) + .2f < in) continue;
                    if (f.yields == 1 &&
                        out + .7f < time_for(f.b0 - m.at - shapes[u.kind].front, u.v, 1.4f * M, o.speed))
                        continue;
                    free = false;
                }
                const Aspect s = o.control == Signal ? n.aspect(o.joint, o.stage) : Green;
                if (free && f.yields == 1 && (s == Green || s == Amber))
                    for (int32_t h = coming_head_[f.other]; h >= 0 && free; h = coming_next_[h]) {
                        const Car& u = cars_[coming_[h].car];
                        if (u.blocked && u.v < .6f * M || u.why == Politeness) continue;
                        const float d = coming_[h].d + f.b0 - shapes[u.kind].front;
                        if (s == Amber && d > u.v * u.v / (2 * 3.f * M) + 2 * M) continue;
                        free = out + 1.1f - .5f * clampf(c.waited / 15, 0.f, 1.f) < time_for(d, u.v, 1.5f * M, o.speed);
                    }
            }
            (void)hold;
            if (!free) {
                c.holding = true;
                c.why = NoGap;
                plead_[me_.lane] = (std::max)(plead_[me_.lane], c.waited);
                a = (std::min)(a, stop_in(c.v, q.hold - nose));
                stuck_at_line = nose > q.hold - 2 * M;
                only_before = true;
            } else {
                c.claim[i].seq = seq_++;
                c.waited = 0;
            }
        }
        for (int j = 0; j < q.nconf; ++j) {
            const Conflict& f = n.conflicts[q.conf + j];
            if (f.how & 4 || nose > f.a0 - .1f * M && !(f.how & 8) || only_before && f.a0 >= q.hold) continue;
            for (int32_t h = has_head_[f.other]; h >= 0; h = has_next_[h]) {
                if (has_[h].first == me) continue;
                const Car& u = cars_[has_[h].first];
                const Claim& m = u.claim[has_[h].second];
                const float rear = m.at - tail_of(u.kind), unose = m.at + shapes[u.kind].front;
                if (rear > f.b1) continue;
                const float room = f.a0 - nose;
                if (f.how & 8) {
                    const float mine_ = q.length - me_.at, his = n.lanes[f.other].length - m.at;
                    if (room <= 0 && unose < f.b0) continue;        // I am in it already, he is not
                    const bool in = unose >= f.b0 && room > 0;
                    if (!in && u.holding) continue;                 // he gives way to me: were I to wait for him, we should stand here for ever
                    if (!in && (his > mine_ + .5f || fabsf(his - mine_) <= .5f && m.seq > me_.seq)) continue;
                    const float gap = mine_ - his - tail_of(u.kind) - front;
                    const float q2 = gap > (std::max)(room, 0.f) ? brake_for(c.v, gap, u.v, c)
                                     : room > 0                  ? stop_in(c.v, room)
                                                                 : clampf((u.v * .6f - c.v) * 2.5f, -4 * M, 0.f);
                    if (q2 < a) { a = q2; c.why = InJunction; c.whom = int16_t(has_[h].first); }
                    if (q2 < 0) blocked = true;
                } else {
                    const bool heavy_u = u.kind == BusK || u.kind == Coach;
                    const float margin = heavy_u ? .55f : .25f;
                    if (unose < f.b0 - .1f * M) {
                        if (u.holding && f.b0 > n.lanes[f.other].hold - 60 || m.seq > me_.seq) continue;
                        if (time_for(f.b1 - rear + (heavy_u ? .9f * M : 0.f), u.v, 1.4f * M, 6 * M) + margin < time_for(room, c.v, b.pull, 7 * M))
                            continue;
                    } else if (time_for(f.b1 - rear + (heavy_u ? .9f * M : 0.f), u.v, 1.2f * M, 6 * M) + (heavy_u ? .4f : .1f) < room / (std::max)(c.v, 1 * M))
                        continue;
                    const float q2 = stop_in(c.v, room);
                    if (q2 < a) { a = q2; c.why = InJunction; c.whom = int16_t(has_[h].first); }
                    if (q2 < 0) blocked = true;
                }
            }
        }
    }
    // ---- people on crossings
    // Those beyond the lights do not know that his green is short: they hear of him while it is red, too.
    if (c.walked >= 0) { if (c.waited > 18) n.cross[c.walked].held = (std::max)(n.cross[c.walked].held, c.waited); else if (c.waited <= 0) c.walked = -1; }
    base = 0;
    for (int k = -1; k < c.npath && base - c.s < 100 * M; ++k) {        // people look further than he has to
        const Lane& q = n.lanes[k < 0 ? c.lane : c.path[k]];
        for (int i = 0; i < q.ncross; ++i) {
            const uint32_t ci = n.cover_of[q.cross + i];
            const Cover& v = n.covers[ci];
            const int xi = n.cover_cross[ci];
            const Crossing& x = n.crossings[xi];
            CrossBoard& t = n.cross[xi];
            const float d = base + v.s0 - c.s - front;
            const float d_end = base + v.s1 - c.s - front;
            if (d < -.4f * M) continue;
            if (c.blue) t.relief = (std::max)(t.relief, 2.f);       // a siren: who is at the kerb stays there
            // Keep pedestrian crossings clear: do not pull onto a crossing when a stopped queue or held junction line
            // immediately beyond it leaves no room for our body to clear the far side of the crossing.
            if (!c.blue && d > -.15f * M && d < look && c.waited < 12.f) {
                const bool q_blocks = leader < kFar && lead_v < 1.2f * M &&
                                      leader > d - .6f * M && leader < d_end + length_of(c.kind) + .7f * M;
                const bool j_blocks = k < 0 && stuck_at_line && !c.nclaim &&
                                      (l.length - v.s0 + 1.1f * M) < 3.7f * M &&
                                      (l.length - c.s - front) < d_end + length_of(c.kind) + .6f * M;
                if (q_blocks || j_blocks) {
                    const float q2 = stop_in(c.v, d - 1.1f * M);
                    if (q2 < a) { a = q2; c.why = q_blocks ? Follows : c.why; c.whom = q_blocks ? int16_t(lead) : -1; }
                    blocked = true;
                    continue;
                }
            }
            // The board predicts 1.4 seconds of walking. Allow for the rest
            // of the stopping time, especially across several fast lanes.
            const float spare = .65f * M + clampf((c.v / (4.f * M) - 1.4f) * 1.5f * M, 0.f, 3.f * M);
            const float span = x.left + x.right, lo = (x.left - v.c1 - b.half - spare) / span,
                        hi = (x.left - v.c0 + b.half + spare) / span;
            const int i0 = int(clampf(lo * 32, 0.f, 31.f)), i1 = int(clampf(hi * 32, 0.f, 31.f));
            const uint32_t mask = (i1 >= 31 ? 0xFFFFFFFFu : (1u << (i1 + 1)) - 1) & ~((1u << i0) - 1);
            const float hard = c.v * c.v / (2 * (std::max)(d - .8f * M, .05f * M));
            const bool there = d < look && (t.on & mask) != 0;
            const bool give =
                !c.blue && t.relief <= 0 && (x.kind == ZebraX ? (t.waiting || t.on) && hard < 2.9f * M :
                                             // out of kindness
                                x.kind == Gap && t.asks > 9 + 14 * c.temper && c.v < 11 * M && hard < 1.8f * M);
            // A standalone pelican is on an uninterrupted lane. No junction
            // approach controls this lane. Stop at this cover's own line.
            const bool pelican = x.kind == LightsX && x.joint >= 0 && n.joints[x.joint].pad == prom::crossing;
            const auto lamp = pelican ? n.aspect(x.joint,0) : Green;
            if (there || give || (pelican && lamp != Green && (lamp != Amber || hard < 3.5f*M))) {
                const float q2 = stop_in(c.v, d - 1.1f * M);
                if (q2 < a) { a = q2; c.why = People; c.whom = int16_t(xi); }
                blocked = true;
                t.held = (std::max)(t.held, c.waited);
                if (d < 5 * M) stuck_at_line = true;
                continue;                                   // (they are not in order: there may be one before it)
            }
            // Somebody is on it, if not before him: no faster than he could stop.
            if (t.on && d < look) {
                const float ok = sqrtf(2 * 3.4f * M * (std::max)(d - .6f * M, 0.f)) + 1.7f * M;
                if (c.v > ok) a = (std::min)(a, clampf((ok - c.v) * 2.5f, -3.2f * M, 0.f));
            }
            // Red lights and queues hold him anyway; everybody else is worth waiting for.
            const float eta =
                asked && base > c.s && k >= 0 ? 99.f : time_for(d, c.v, 1.2f * M, (std::max)(q.speed * .8f, c.v));
            if (!(leader < d + front && lead_v < 1 * M && leader > 0) && !(c.v < .3f * M && blocked)) {
                float& come = t.come[v.c0 + v.c1 > 0 ? 0 : 1];
                come = (std::min)(come, eta);
            }
        }
        base += q.length;
        if (asked && k >= 0 && base > c.s + look) break;
    }
    // ---- things that do not belong on a road
    c.horn = (std::max)(0.f, c.horn - kStep);
    c.pass = (std::max)(0.f, c.pass - kStep);
    bool person_front = false;
    float ov = 0, oleft = 0, oright = 0;
    uint8_t person = 0;
    if (w.count || !loose_.empty()) {
        const float gap = obstacle_ahead(c, me, w, c.v * 2.8f + 11 * M, squeeze < kFar && c.over ? squeeze : want, ov, oleft, oright, person);
        if (gap < kFar) {
            // Round it, if it stands: to the right or to the left, whichever is less out of the way.
            const float r = oright - b.half - (person ? .8f : .35f) * M,
                        lft = oleft + b.half + (person ? .8f : .35f) * M;
            const bool passing = person == Rider && ov > .6f * M && ov < 6.5f * M && l.length - c.s > 24 * M;
            const bool still = fabsf(ov) < .6f * M || passing;
            float go = kFar;
            if (still && l.kind == Road && (passing || c.held > (person ? 3.f : 1.f) || c.pass > 0 || !person && gap > 9 * M)) {
                const float mid = -n.middle[c.lane] + b.half + .05f * M;
                if (!passing && lft <= free_left) go = lft;
                if (r >= free_right && (fabsf(r) < fabsf(go) || c.pass > 0 && c.way_round < 0) &&
                    !(c.pass > 0 && c.way_round > 0 && go < kFar)) {
                    const float path = gap + front + 2 * b.base + tail + 2 * M;
                    if (r >= mid || c.bypass || facing_clear(c, path, path / (3 * M))) {
                        go = r;
                        if (r < mid) c.bypass = true;
                    }
                }
            }
            const float off = go < kFar ? fabsf(go - c.side) : kFar, lag = go < kFar ? fabsf(go - c.rside) : 0.f;
            // Far enough over before he gets there? The tail comes after.
            const bool clear =
                go < kFar && (off < .3f * M && (gap < 0 || lag < .6f * M) || off / .5f + .8f * b.base < gap);
            if (go < kFar) {
                want = go;
                c.way_round = go;
                squeeze = kFar;
                c.pass = 1.6f;
                a = (std::min)(a, clampf(((passing ? 8.f : person ? 2.2f : 3.6f) * M - c.v) * 1.5f, -3 * M, kPull));
            }
            if (go < kFar && l.kind == Road && c.v < .2f * M && c.held > 3.5f && !clear)
                c.shunt = (std::max)(c.shunt, 1.f);
            if (!clear) {
                // Physics decides whether he can still stop.
                const float hard = c.v > ov ? (c.v - ov) * (c.v - ov) / (2 * (std::max)(gap - .6f * M, .05f * M)) : 0.f;
                const float q =
                    hard > 4 * M ? -clampf(hard * 1.15f, 0.f, kHard)
                                 : (std::min)(brake_for(c.v, gap + (person ? .2f : -.2f) * M, (std::max)(ov, 0.f), c),
                                              stop_in(c.v, gap - .9f * M));
                if (hard > 5 * M && c.v > 4 * M && c.horn <= 0) {
                    say(Braked, me, c.v);
                    if (person != 1) {
                        say(Horn, me, .6f);
                        c.horn = 2.5f;
                        c.toots = (std::max)(c.toots, uint8_t(1));
                    }
                }
                if (q < a) { a = q; c.why = person == 1 ? People : InTheWay; c.whom = -1; }
                blocked = true;
                if (person == 1) {
                    person_front = true;
                } else {
                    c.held += kStep;
                    const bool rude = c.temper > .93f;
                    if (c.v < .8f * M && c.horn <= 0 && c.held > 1.8f + 2.6f * (1 - c.temper) && !c.blue &&
                        (!c.toots || c.toots < (rude ? 5 : c.temper > .55f ? 2 : 1))) {
                        say(Horn, me, !c.toots ? .22f : rude ? .85f : .45f);
                        ++c.toots;
                        c.horn = rude ? 5.f + 3 * dice_.unit() : 11.f + 9 * dice_.unit();
                    }
                }
            }
        }
    }
    // ---- town pedestrians on or beside the carriageway
    if (w.feet && w.nfeet > 0) {
        const float look_f = c.v * 2.2f + 5.8f * M;
        const float hx = sinf(c.yaw), hz = cosf(c.yaw);
        const float b_front = b.base * .5f + front;
        float fgap = kFar, fv = 0.f, fleft = 0.f, fright = 0.f;
        for (int i = 0; i < w.nfeet; ++i) {
            const Foot& f = w.feet[i];
            const float dx = f.x - c.x, dz = f.z - c.z;
            if (fabsf(dx) > look_f + 4 * M || fabsf(dz) > look_f + 4 * M) continue;
            const float lon = dx * hx + dz * hz;
            const float lat = -dx * hz + dz * hx;           // left positive
            if (lon < b_front - .45f * M || lon > b_front + look_f) continue;
            const float v_lon = f.vx * hx + f.vz * hz;
            const float v_lat = -f.vx * hz + f.vz * hx;
            const float t_arr = clampf((std::max)(0.f, lon - b_front) / (std::max)(c.v, 2.f * M), 0.f, 1.2f);
            const float lat_p = lat + v_lat * t_arr;
            const float lon_p = lon + v_lon * t_arr;
            const float half_c = b.half + f.r + .20f * M;
            const bool in_now = fabsf(lat) < half_c;
            const bool in_pred = fabsf(lat_p) < half_c && lon_p > b_front - .3f * M;
            const bool crosses = lat * lat_p <= 0.f && lon_p > b_front - .3f * M && lon_p < b_front + look_f;
            if (!in_now && !in_pred && !crosses) continue;
            // If walking steadily out of our path well ahead of us, do not slam on brakes
            if (!in_pred && !crosses && fabsf(lat_p) > half_c + .45f * M && lon - b_front > c.v * .85f + 3.2f * M)
                continue;
            const float g = (std::min)(lon, lon_p) - b_front - f.r;
            if (g < fgap) {
                fgap = g;
                fv = v_lon;
                fleft = c.side + lat + f.r;
                fright = c.side + lat - f.r;
            }
        }
        if (fgap < kFar) {
            // After waiting > 12 s on a straight road, try passing slowly around a stationary person if clear
            bool bypassed = false;
            if (c.held > 12.f && fabsf(fv) < .4f * M && l.kind == Road) {
                const float r = fright - b.half - .8f * M, lft = fleft + b.half + .8f * M;
                const float mid = -n.middle[c.lane] + b.half + .05f * M;
                float go = kFar;
                if (lft <= free_left) go = lft;
                if (r >= free_right && fabsf(r) < fabsf(go)) {
                    const float path = fgap + front + 2 * b.base + tail + 2 * M;
                    if (r >= mid || facing_clear(c, path, path / (3 * M))) go = r;
                }
                if (go < kFar) {
                    want = go;
                    c.way_round = go;
                    c.pass = 1.6f;
                    const float off = fabsf(go - c.side);
                    if (off < .3f * M || off / .5f + .8f * b.base < fgap) {
                        a = (std::min)(a, clampf((2.0f * M - c.v) * 1.5f, -3 * M, kPull));
                        bypassed = true;
                    }
                }
            }
            if (!bypassed) {
                const float hard = c.v > fv ? (c.v - fv) * (c.v - fv) / (2 * (std::max)(fgap - .5f * M, .05f * M)) : 0.f;
                const float q = hard > 4 * M
                    ? -clampf(hard * 1.15f, 0.f, kHard)
                    : (std::min)(brake_for(c.v, fgap + .1f * M, (std::max)(fv, 0.f), c), stop_in(c.v, fgap - .85f * M));
                if (q < a) { a = q; c.why = People; c.whom = -1; }
                blocked = true;
                person_front = true;
                // Propagate wait to any nearby crossing board so kerb relief works cleanly
                for (int j = 0; j < l.ncross; ++j) {
                    const uint32_t ci = n.cover_of[l.cross + j];
                    if (fabsf(n.covers[ci].s0 - (c.s + front + fgap)) < 8.f * M)
                        n.cross[n.cover_cross[ci]].held = (std::max)(n.cross[n.cover_cross[ci]].held, c.waited + c.held);
                }
            }
        }
    }
    if (person_front) {
        c.held += kStep;
        // Stop for a person in front; sound the horn after 4 s at most once.
        if (c.v < .8f * M && c.horn <= 0 && c.held >= 4.f && !c.blue && c.toots == 0) {
            say(Horn, me, .26f);
            c.toots = 1;
            c.horn = 12.f;
        }
    } else if (!blocked) {
        if ((c.held = (std::max)(0.f, c.held - 2 * kStep)) <= 0 && c.horn <= 0) c.toots = 0;
    }
    if (squeeze < kFar) want = (std::min)(want, squeeze);
    else if (squeeze_left > -kFar) want = (std::max)(want, squeeze_left);
    (void)pass_end;
    // ---- where he means to stop
    if (c.stop >= 0) {
        const Stop& t = n.stops[c.stop];
        if (t.lane == c.lane || c.lane == n.lanes[t.lane].right) {
            const float d = t.s - c.s;
            if (d < 34 * M && d > -1 * M) {
                const float pull_off = t.off + .35f * M;
                want = pull_off;
                free_left = (std::max)(free_left, pull_off);
                a = (std::min)(a, glide_to(c.v, d));
                // At the pole, pulled close to the kerb, or as near as traffic lets him.
                const bool kerb_ok = fabsf(pull_off - c.side) < .35f * M || c.held > 4 || d < -.25f * M;
                if ((d < .45f * M && kerb_ok || c.held > 8 && d < 3.5f * M) && c.v < .45f * M) {
                    c.doing = Serving;
                    c.v = 0;
                    float dwell = 6 + 5 * dice_.unit();
                    // Headway regulation: hold longer if another bus of the same route & leg is close ahead, shorter if close behind
                    if (c.route >= 0) {
                        const float hx = sinf(c.yaw), hz = cosf(c.yaw);
                        for (size_t j = 0; j < cars_.size(); ++j) {
                            if (int(j) == me) continue;
                            const Car& u = cars_[j];
                            if (u.doing == Nothing || u.kind != BusK || u.route != c.route || u.leg != c.leg) continue;
                            const float dx = u.x - c.x, dz = u.z - c.z, dist = hypotf(dx, dz);
                            if (dist < 125 * M) {
                                if (dx * hx + dz * hz > 0) dwell = (std::max)(dwell, 15.f + 5.f * dice_.unit());
                                else dwell = (std::min)(dwell, 4.f);
                            }
                        }
                    }
                    c.dwell = dwell;
                    n.halt[c.stop].bus = me;
                    n.halt[c.stop].number = n.routes[c.route].number;
                    n.halt[c.stop].seats = 30;
                    const float sn = sinf(c.yaw), cs = cosf(c.yaw);
                    const float door_ahead = b.base * .5f + b.front - 1.15f * M, door_left = b.half + .35f * M;
                    n.halt[c.stop].dx = c.x + sn * door_ahead - cs * door_left;
                    n.halt[c.stop].dz = c.z + cs * door_ahead + sn * door_left;
                    n.halt[c.stop].arrived = uint8_t(1 + (mix(c.id ^ uint32_t(c.stop) ^ tick_) % 2));
                    say(DoorsOpen, me, 0);
                }
            } else if (d <= -1 * M) c.stop = -1;
        }
    }
    if (c.goal >= 0 && c.post >= 0 &&
        (c.lane == goals_[c.goal].lane || int(goals_[c.goal].lane) == l.left || int(goals_[c.goal].lane) == l.right)) {
        const float d = c.post - 6 * M - c.s;
        a = (std::min)(a, glide_to(c.v, (std::max)(d, 0.f), c.blue ? 2.6f : 1.1f));
        if (d < .6f * M && c.v < .4f * M) { c.doing = Serving; c.v = 0; c.dwell = c.kept >= 0 ? c.kept : 60.f; }
    }
    if (c.post >= 0 && c.npath) {                           // his place may lie just behind a corner: he has to be slow before it
        float to = l.length;
        for (int k = 0; k < c.npath; ++k) {
            if (c.path[k] == goals_[size_t(c.goal)].lane) {
                const float d = (std::max)(to + c.post - 6 * M - c.s, 2 * M), firm = c.blue ? 2.6f : 1.1f;
                if (c.v > sqrtf(2 * firm * M * d) - .4f * M) a = (std::min)(a, glide_to(c.v, d, firm));
                break;
            }
            to += n.lanes[c.path[k]].length;
        }
    }
    // Near enough, and he cannot get nearer: a queue before him, his place behind him, the wrong lane. He stops where he is.
    if (c.post >= 0 && l.kind == Road && c.doing == Driving) {
        const float dx = c.tx - c.x, dz = c.tz - c.z, d = hypotf(dx, dz), ahead = dx * sinf(c.yaw) + dz * cosf(c.yaw);
        if (d < 42 * M && (c.halt_at > 0 || c.still > 2.5f || ahead < 2 * M)) {
            c.halt_at = 1;
            want = free_left;
            a = (std::min)(a, c.v > .3f * M ? -2.8f * M : -1 * M);
            if (c.v < .4f * M) { c.doing = Serving; c.v = 0; c.halt_at = 0; c.dwell = c.kept >= 0 ? c.kept : 60.f; }
        } else c.halt_at = 0;
    }
    if (c.bay >= 0 && n.bays[c.bay].lane == c.lane) {
        const Bay& t = n.bays[c.bay];
        if (t.kind != Row) {
            const float d = t.s + b.base - c.s;
            a = (std::min)(a, slow_for(c.v, d, 24 * M));
            if (d < 24 * M) {
                if (t.kind != Stand || d < 17 * M) {          // past those who stand there already
                    want = t.off;
                    if (t.kind == Stand) free_left = (std::max)(free_left, t.off);
                }
                a = (std::min)(a, glide_to(c.v, d));
                if (d < .4f * M && c.v < .4f * M) { c.doing = Serving; c.v = 0; c.dwell = (t.kind == Stand ? 50 : 40) + (t.kind == Stand ? 230 : 120) * dice_.unit(); }
            }
        } else {
            const float x = 2.75f * kBlock, d = t.s + x + b.base - c.s;
            a = (std::min)(a, slow_for(c.v, d, 30 * M));
            if (d < 30 * M) {
                a = (std::min)(a, glide_to(c.v, d));
                if (d < .3f * M && c.v < .3f * M && fabsf(c.side) < .15f * kBlock) {
                    c.doing = Arriving;
                    c.v = 0;
                    c.u = c.s - b.base - t.s;
                    c.skew = c.side;
                    c.dwell = .8f;
                }
            }
        }
    }
    if (c.trouble > 0) {                                        // it rolls out, on to the grass if there is any
        if (c.halt_at <= 0) c.halt_at = c.s + c.v * c.v / (2 * 1.1f * M) + 16 * M;
        if (l.flags & Country) free_left = l.kerb + .95f * kBlock - b.half;
        want = free_left;
        a = (std::min)(a, glide_to(c.v, c.halt_at - c.s));
        if (l.length - c.s < 25 * M || l.kind != Road) { c.trouble = 0; c.halt_at = 0; }        // it has caught itself
        else if (c.v < .25f * M && (c.halt_at - c.s < 1.5f * M || c.still > 3)) {
            c.doing = Serving;
            c.v = 0;
            c.halt_at = 0;
            c.dwell = 100 + 170 * dice_.unit();
        }
    }
    if (l.kind == Road && fabsf(want) > .3f * kBlock) c.flash = int8_t(want > 0 ? 1 : -1);
    else c.flash = int8_t(l.flags & Country && c.side < -.6f * kBlock ? 1 : 0);
    c.want = clampf(want, free_right, free_left);
    if (low <= high) c.want = clampf(c.want, low, high);
    // Nor into somebody at his flank.
    const auto flank = [&](const Obstacle& o) {
        const float hx = sinf(c.yaw), hz = cosf(c.yaw), dx = o.x - c.x, dz = o.z - c.z, lon = dx * hx + dz * hz,
                    lat = dz * hx - dx * hz, cs = fabsf(hx * sinf(o.yaw) + hz * cosf(o.yaw)),
                    sn = fabsf(hx * cosf(o.yaw) - hz * sinf(o.yaw)), len = (o.front + o.rear) * .5f;
        const float wl = cs * len + sn * o.half, ww = sn * len + cs * o.half;
        if (o.id == c.id || lon > b.base * .5f + front + wl + 1.2f * M || lon < -b.base * .5f - b.rear - wl) return;
        const float room = fabsf(lat) - ww - b.half - .25f * M;
        if (room < -.45f * M || room > 3 * M) return;       // under his wheels, or far enough
        if (lat > 0) c.want = (std::min)(c.want, (std::max)(c.side, c.rside) + room);
        else c.want = (std::max)(c.want, (std::min)(c.side, c.rside) - room);
    };
    for (int i = 0; i < w.count; ++i) flank(w.things[i]);
    for (const Obstacle& o : loose_) flank(o);
    if (c.bypass && c.pass <= 0 && squeeze == kFar && c.side > -n.middle[c.lane] + b.half) c.bypass = false;
    // The two planned turns may diverge safely only if both cars are
    // already in line. During a merge, yield to the car still abreast
    // in the destination lane before committing to a different turn.
    if (c.from >= 0 && l.kind == Road && c.nclaim && c.npath &&
        c.side * c.want > 0 && fabsf(c.want) > .55f * M) {
        for (uint32_t j = 0; j < on_count_[c.lane]; ++j) {
            const On& other = on_[on_first_[c.lane] + j];
            if (other.car == me) continue;
            const Car& u = cars_[other.car];
            if (u.lane != c.lane || u.from >= 0 || u.doing != Driving ||
                !u.npath || u.path[0] == c.path[0]) continue;
            if (other.s + shapes[u.kind].front < c.s - tail - .3f * M ||
                other.s - tail_of(u.kind) > c.s + front + .4f * M) continue;
            a = (std::min)(a, stop_in(c.v, l.length - c.s - front - 4.f * M));
            break;
        }
    }
    // Prevent a bus or coach from stalling indefinitely on an empty road due to stale junction claims or a stuck crossing walker
    if ((c.kind == BusK || c.kind == Coach) && leader > 7 * M &&
        (c.still > 10.f && (c.why == InJunction || c.why == NoGap || c.why == WrongLane || c.why == Nobody) ||
         c.still > 25.f && c.why == People)) {
        c.nclaim = 0;
        c.holding = false;
        c.waited = 0;
        c.still = 0;
        c.swap = false;
        c.npath = 0;
        a = (std::max)(a, .8f * M);
    }
    c.a = clampf(a, -kHard, b.pull * 1.2f);
    c.blocked = blocked;
    c.brake = c.a < -.5f * M || c.v < .15f * M && blocked;
    if ((stuck_at_line || asked && c.v < 1 * M) && c.v < 1.5f * M) c.waited += kStep;
    else if (!blocked) c.waited = (std::max)(0.f, c.waited - kStep);
}

// ------------------------------------------------------------------------------------------------ the other lane
void Traffic::lane_change(Car& c, int me) {
    const Net& n = *net_;
    const Lane& l = n.lanes[c.lane];
    if (l.kind != Road || c.nclaim && c.claim[c.nclaim - 1].at < 0 || fabsf(c.side) > .3f * kBlock || c.bay >= 0)
        return;
    const float left_ = l.length - c.s;
    const float across = 2.05f * kBlock / (c.v < 4 * M ? .5f : .22f) + 1.5f * M;       // the way he needs for it
    if (left_ < across) return;
    int to = -1;
    const bool must = c.swap;
    if (must) {
        bool swap = false;
        const uint16_t m = onward(c, c.lane, swap);
        if (swap) to = m;
    } else if ((l.left >= 0 || l.right >= 0) && left_ > 34 * M && (tick_ + uint32_t(me)) % 20 == 0 && c.route < 0) {
        // Whose queue is shorter, if both lead where he wants to go?
        const int m = l.left >= 0 ? l.left : l.right;
        float mine = kFar, other = kFar;
        for (uint32_t k = 0; k < on_count_[c.lane]; ++k) {
            const On& o = on_[on_first_[c.lane] + k];
            if (o.car != me && o.s > c.s) mine = (std::min)(mine, o.s - c.s);
        }
        for (uint32_t k = 0; k < on_count_[m]; ++k) {
            const On& o = on_[on_first_[m] + k];
            if (o.s > c.s - 6 * M) other = (std::min)(other, o.s - c.s);
        }
        const uint16_t* cost = cost_.data() + size_t((std::max)(int(c.goal), 0)) * n.lanes.n;
        if (mine < 26 * M && other > mine + 16 * M && c.v < l.speed * .75f && cost[m] <= cost[c.lane] + 15) to = m;
    }
    if (to < 0) return;
    c.flash = int8_t(to == l.left ? 1 : -1);
    const float s = c.s * n.lanes[to].length / l.length;
    const float eager = must ? clampf(1 - c.waited / 10, .25f, 1.f) * (left_ < 40 * M ? .6f : 1.f) : 1.f;
    for (uint32_t k = 0; k < on_count_[to]; ++k) {
        const On& o = on_[on_first_[to] + k];
        const Car& u = cars_[o.car];
        if (o.s >= s) {
            if (o.s - tail_of(u.kind) - s - shapes[c.kind].front <
                (1.5f * M + (std::max)(0.f, c.v - u.v) * 1.8f + c.v * .4f) * eager + .4f * M)
                return;
        } else if (s - tail_of(c.kind) - o.s - shapes[u.kind].front <
                   (1.5f * M + (std::max)(0.f, u.v - c.v) * 2.6f + u.v * .5f) * eager + .4f * M)
            return;
    }
    for (uint32_t i = n.from_first[to]; i < n.from_first[to + 1]; ++i)      // those who are just turning into it
        for (int32_t h = has_head_[n.from[i]]; h >= 0; h = has_next_[h]) {
            const Car& u = cars_[has_[h].first];
            if (has_[h].first == me || u.lane == to) continue;
            const float at = u.claim[has_[h].second].at - n.lanes[n.from[i]].length,
                        gap = s - tail_of(c.kind) - at - shapes[u.kind].front;
            if (gap < 1.5f * M + (std::max)(0.f, u.v - c.v) * 2.6f + u.v * .5f) return;
        }
    if (c.v < .5f * M && c.a <= 0 && !must) return;
    const Spot q = n.at(c.lane, c.s, c.hint);
    const float px = q.x - cosf(q.yaw) * c.side, pz = q.z + sinf(q.yaw) * c.side;
    float side = 0;
    c.from = int16_t(c.lane);
    c.s = n.nearest(uint32_t(to), px, pz, side);
    c.side = side;
    c.lane = uint16_t(to);
    c.hint = 0;
    c.swap = false;
    c.npath = 0;
    if (c.route >= 0) {
        const Route& r = n.routes[c.route];
        for (int k = c.chain; k < r.nlanes[c.leg]; ++k)
            if (n.chains[r.lanes[c.leg] + k] == c.lane) {
                c.chain = uint16_t(k);
                break;
            }
    }
}

// ------------------------------------------------------------------------------------------------ wheels
void Traffic::place_car(Car& c) {
    const Net& n = *net_;
    const Lane& l = n.lanes[c.lane];
    const Shape& b = shapes[c.kind];
    const Spot q = n.at(c.lane, c.s, c.hint);
    const float fx = q.x - cosf(q.yaw) * c.side, fz = q.z + sinf(q.yaw) * c.side;       // left of the way he looks
    float yaw;
    if (l.kind == About) {
        yaw = q.yaw + c.skew * clampf(1 - c.s / (1.6f * M), 0.f, 1.f);
        c.rx = fx - sinf(yaw) * b.base;
        c.rz = fz - cosf(yaw) * b.base;
    } else {
        const float dx = fx - c.rx, dz = fz - c.rz, d = (std::max)(hypotf(dx, dz), 1.f);
        yaw = atan2f(dx, dz);
        c.rx = fx - dx / d * b.base;
        c.rz = fz - dz / d * b.base;
    }
    c.yaw = yaw;
    c.rside = c.side - b.base * sinf(turn_to(yaw, q.yaw));
    c.x = (fx + c.rx) * .5f;
    c.z = (fz + c.rz) * .5f;
}
void Traffic::publish(Car& c, int me) {
    const Net& n = *net_;
    const Shape& b = shapes[c.kind];
    const float hx = sinf(c.yaw), hz = cosf(c.yaw), h = b.base * .5f;
    // JOY wheels. Let both tyres carry the axle through a bend or a dropped kerb.
    const auto axle = [&](float d) {
        const float x = c.x + hx*d, z = c.z + hz*d, w = b.half*.84f;
        if (z < 0) return n.road(x,z);
        const auto tyre = [&](float a) {
            const float u = x+hz*a, v = z-hx*a;
            return n.height(u,v) - ((n.lies(u,v) & 8) ? kKerb : 0.f);
        };
        return (tyre(w) + tyre(-w))*.5f;
    };
    const float f = axle(h), r = axle(-h);
    c.was = c.now;
    c.now = {c.x, (f + r) * .5f, c.z, c.was.yaw + turn_to(c.was.yaw, c.yaw), atan2f(f - r, b.base), c.wheel, c.steer};
    if (!c.seen) { c.was = c.now; c.seen = true; }
    // Keep the two samples on the same revolution, including in reverse.
    c.was.wheel = c.now.wheel - turn_to(c.was.wheel, c.now.wheel);
    if (c.kind != BusK && c.kind != Coach && c.kind != Tractor && !c.knocked) {
        const float lateral = c.v * (c.now.yaw - c.was.yaw) / (M * kStep);
        const float lean = clampf(-.009f * lateral, -.046f, .046f);
        const float dive = c.doing == Driving && c.v > .2f * M ? clampf(.0045f * c.a / M, -.028f, .012f) : 0.f;
        c.now.lean = c.was.lean + .18f * (lean - c.was.lean);
        c.now.dive = c.was.dive + .21f * (dive - c.was.dive);
    }
    if (c.kind == Lorry && c.doing == Serving && c.bay >= 0 && n.bays[c.bay].kind == Goods)
        c.now.shutter = ease(c.was.shutter, c.dwell > 2.f ? 1.f : 0.f, .75f * kStep);
    Vehicle& v = out_[me];
    v.was = c.was;
    v.now = c.now;
    v.speed = c.lamps & ReverseLamp ? -c.v : c.v;
    if (c.shunt >= 1 && c.doing == Driving) v.speed = (c.now.wheel - c.was.wheel) * b.wheel / kStep;
    v.id = c.id;
    v.seed = c.seed;
    v.tint = c.tint;
    v.kind = c.kind;
    v.doing = c.doing;
    v.lamps = c.lamps;
    v.blink = uint8_t((tick_ + c.seed % 20) % 22 < 11);
    v.why = c.v < 1 * M ? c.why : uint8_t(Nobody);
    v.whom = c.whom;
    v.lane = c.lane;
    v.route = c.route >= 0 ? net_->routes[c.route].number : uint16_t(0);
}
void Traffic::move(Car& c, int me, const Scene& w) {
    Net& n = *net_;
    const Shape& b = shapes[c.kind];
    const float v0 = c.v;
    if (c.shunt >= 1 && (fabsf(c.side - c.want) > .25f * M || fabsf(c.rside - c.want) > .5f * M)) {
        // No room to swing out: forward and back on full lock, half a metre at a time.
        const float was = sinf((c.shunt - 1) * 2 * kPi / 4.2f);
        c.shunt += kStep;
        const float d = (sinf((c.shunt - 1) * 2 * kPi / 4.2f) - was) * -.6f * M;
        c.s = (std::max)(0.f, c.s + d);
        for (int k = 0; k < c.nclaim; ++k) c.claim[k].at += d;
        c.side += clampf(c.want - c.side, -.28f * M * kStep, .28f * M * kStep);
        c.v = 0;
        c.slide = 0;
        const Spot at = n.at(c.lane, c.s, c.hint);
        const float drag = clampf(c.want - c.rside, -.25f * M * kStep, .25f * M * kStep);
        c.rx -= cosf(at.yaw) * drag;
        c.rz += sinf(at.yaw) * drag;
        place_car(c);
        c.steer = ease(c.steer, (c.want > c.side ? -.6f : .6f) * (d < 0 ? -1.f : 1.f), 1.2f * kStep);
        c.wheel = std::fmod(c.wheel + d / b.wheel, 2 * kPi);
        c.lamps = uint8_t((c.want > c.side ? LeftLamp : RightLamp) | (d < 0 ? ReverseLamp : 0) |
                          (lamps_needed(w) ? HeadLamp : 0));
        c.still += kStep;
        return;
    }
    c.shunt = 0;
    c.v = clampf(c.v + c.a * kStep, 0.f, b.top);
    if (c.v < 6 && c.a <= 0) c.v = 0;
    float ds = (v0 + c.v) * .5f * kStep;
    const Lane& here = n.lanes[c.lane];
    if (here.kind == About) {
        // Net marks the two changes of gear in the front axle path.
        // Pace alone only slows him down. Come to rest at the mark.
        if (c.change > 0) {
            c.change -= kStep;
            c.v = ds = 0;
            c.brake = true;
        } else for (int j = 1; j + 1 < here.count; ++j) {
            const int k = here.first + j;
            const float d = n.along[k] - c.s;
            if (d <= 0 || n.pace[k] != 90.f) continue;
            const float v = sqrtf(2 * 1.9f * M * (std::max)(d - v0 * kStep, 0.f));
            if (c.v > v) {
                c.brake = true;
                c.v = v;
                ds = (v0 + c.v) * .5f * kStep;
            }
            if (ds >= d || v == 0) {
                ds = d;
                c.v = 0;
                c.change = .37f;
                c.brake = true;
            }
            break;
        }
    }
    const Spot before = n.at(c.lane, c.s, c.hint);
    const float bx = before.x - cosf(before.yaw) * c.side, bz = before.z + sinf(before.yaw) * c.side;
    // Sideways only as he rolls, and gently (slightly crisper pull-in angle when berthing at a bus stop).
    const bool pulling_in = c.stop >= 0 &&
        (n.stops[c.stop].lane == c.lane || c.lane == n.lanes[n.stops[c.stop].lane].right) &&
        n.stops[c.stop].s - c.s < 34 * M && n.stops[c.stop].s - c.s > -1 * M;
    const float rate = pulling_in
        ? (std::min)(1.85f * M, c.v * (c.v < 6.f * M ? .76f : .40f))
        : (std::min)(1.25f * M, c.v * (c.v < 4 * M ? .55f : .24f));
    const float slide = clampf((c.want - c.side) * (pulling_in ? 2.8f : 1.8f), -rate, rate);
    c.slide += clampf(slide - c.slide, -(pulling_in ? 4.8f : 2.2f) * M * kStep, (pulling_in ? 4.8f : 2.2f) * M * kStep);
    c.slide = clampf(c.slide, -rate, rate);
    c.side += c.slide * kStep;
    if (c.from >= 0 && fabsf(c.side) < .25f * kBlock) c.from = -1;
    c.s += ds;
    for (int k = 0; k < c.nclaim; ++k) c.claim[k].at += ds;
    while (c.s > n.lanes[c.lane].length) {
        const Lane& l = n.lanes[c.lane];
        if (!c.npath) {
            if (l.flags & Leaves) {
                if (looked_at(c.lane) && !hidden(w, c.x, c.z, 12 * M)) { c.s = l.length; c.v = 0; break; }          // not while she looks
                ++stats_.left;
                for (Service& s : service_)
                    if (s.car == me) {
                        s.car = -1;
                        s.leg ^= 1;
                        s.at = 0;
                        s.wait = 40 + 50 * dice_.unit();
                    }
                remove(me);
                return;
            }
            // Arrived where he wanted to park and did not: somewhere else then.
            c.out = 0;
            give_goal(c);
            plan(c, me);
            if (!c.npath) { c.s = l.length; c.v = 0; break; }
        }
        c.s -= l.length;
        c.lane = c.path[0];
        if (n.lanes[c.lane].kind == About) c.skew = turn_to(n.points[n.lanes[c.lane].first].yaw, c.yaw);
        std::copy(c.path + 1, c.path + c.npath, c.path);
        --c.npath;
        c.hint = 0;
        c.from = -1;
        if (c.route >= 0) {
            const Route& r = n.routes[c.route];
            for (int k = c.chain; k < r.nlanes[c.leg]; ++k)
                if (n.chains[r.lanes[c.leg] + k] == c.lane) {
                    c.chain = uint16_t(k);
                    break;
                }
        }
    }
    // Leave is given back when the tail is out.
    for (int k = 0; k < c.nclaim;) {
        if (c.claim[k].at - tail_of(c.kind) > n.lanes[c.claim[k].lane].length + .1f * M) {
            std::copy(c.claim + k + 1, c.claim + c.nclaim, c.claim + k);
            --c.nclaim;
        } else ++k;
    }
    if (!c.nclaim) c.holding = false;
    place_car(c);
    const Lane& l = n.lanes[c.lane];
    const Spot now = n.at(c.lane, c.s, c.hint);
    const float fx = now.x - cosf(now.yaw) * c.side, fz = now.z + sinf(now.yaw) * c.side;
    const float mx = fx - bx, mz = fz - bz, went = hypotf(mx, mz);
    float way = 1;
    if (went > 1) {
        const float hx = sinf(c.yaw), hz = cosf(c.yaw);
        way = mx * hx + mz * hz < 0 ? -1.f : 1.f;
        const float to = clampf(turn_to(c.yaw, atan2f(mx * way, mz * way)), -.66f, .66f);
        c.steer = ease(c.steer, to, 1.6f * kStep * (l.kind == About ? 2.5f : 1.5f));
    }
    c.wheel = std::fmod(c.wheel + way * went / b.wheel, 2 * kPi);
    // Lamps.
    int flash = c.flash;
    if (l.kind == Turn && l.turn && l.turn != 2) {
        // A roundabout entrance bends left even when he is going right.
        // Keep his approach signal through that bend.
        if (c.npath && n.lanes[c.path[0]].kind == Ring)
            flash = (c.lamps & RightLamp) ? -1 : (c.lamps & LeftLamp) ? 1 : 0;
        else flash = l.turn;
    }
    else if ((l.kind == Ring || l.kind == Road) && c.npath) {
        const Lane& q = n.lanes[c.path[0]];
        if (l.length - c.s < 34 * M && q.kind == Turn && q.turn) flash = q.turn == 2 ? -1 : q.turn;
        // roundabout: right for the far side
        if (l.kind == Road && l.length - c.s < 34 * M && q.control == Give && c.npath > 1 && n.lanes[c.path[1]].kind == Ring) {
            float round = 0;
            int j = 1;
            for (; j < c.npath && n.lanes[c.path[j]].kind == Ring; ++j) round += n.lanes[c.path[j]].length;
            flash = round > 23 * M * 2.36f ? -1 : round < 9 * M * 2.36f ? 1 : 0;
        }
    } else if (l.kind == About) flash = -1;
    if (c.swap) flash = c.flash ? c.flash : flash;
    const bool hazard = c.trouble > 0;
    if (c.bay >= 0 && n.bays[c.bay].lane == c.lane && n.bays[c.bay].s - c.s < 25 * M) flash = 1;
    const bool dark = lamps_needed(w);
    c.lamps =
        uint8_t((flash > 0   ? LeftLamp
                 : flash < 0 ? RightLamp
                             : 0) |
                (hazard ? LeftLamp | RightLamp : 0) | (c.brake ? BrakeLamp : 0) | (way < 0 && c.v > 10 ? ReverseLamp : 0) | (dark || c.blue ? HeadLamp : 0) |
                (c.blue ? BlueLamp : 0) | ((c.kind == BusK || c.kind == Coach) && dark ? CabinLamp : 0));
    // "After you": the headlamps twice.
    if (c.wink > 0) { c.wink -= kStep; c.lamps = uint8_t(std::fmod(c.wink, .5f) > .25f ? c.lamps | HeadLamp : c.lamps & ~HeadLamp); }
    c.still = c.v < .2f * M ? c.still + kStep : 0.f;
}

// Into a bay backwards, out of it forwards: two arcs, the rear axle on the line.
void Traffic::manoeuvre(Car& c, int me, const Scene& w) {
    Net& n = *net_;
    const Bay& t = n.bays[c.bay];
    const Shape& b = shapes[c.kind];
    const float x_all = 2.75f * kBlock, off = t.off;
    const float half = 2 * atanf(off / x_all), radius = x_all / (2 * sinf(half));
    const bool in = c.doing == Arriving;
    float v = 0;
    if (c.dwell > 0) {
        c.dwell -= kStep;
        if (!in) {                                          // looks over his shoulder first
            const Lane& l = n.lanes[c.lane];
            const float nose = t.s + x_all + b.base + b.front;
            for (uint32_t k = 0; k < on_count_[c.lane]; ++k) {
                const On& o = on_[on_first_[c.lane] + k];
                if (o.car == me) continue;
                const Car& u = cars_[o.car];
                const float rear = o.s - tail_of(u.kind), front = o.s + shapes[u.kind].front;
                if (rear > nose + 1.5f * M ||
                    front < t.s - b.rear &&
                        (t.s - b.rear - front > u.v * 3.2f + 5 * M || u.v < .3f * M && t.s - b.rear - front > 2.5f * M))
                    continue;
                c.dwell = (std::max)(c.dwell, .7f);
                break;
            }
            if (l.length < nose + .2f * M) c.dwell = 1;
            if (w.count && w.things) {
                for (int i = 0; i < w.count; ++i) {
                    const float dx = w.things[i].x - c.x, dz = w.things[i].z - c.z;
                    if (dx * dx + dz * dz < 7 * M * 7 * M) { c.dwell = (std::max)(c.dwell, 1.f); break; }
                }
            }
            if (w.feet && w.nfeet > 0) {
                for (int i = 0; i < w.nfeet; ++i) {
                    const float dx = w.feet[i].x - c.x, dz = w.feet[i].z - c.z;
                    if (dx * dx + dz * dz < 5 * M * 5 * M) { c.dwell = (std::max)(c.dwell, .8f); break; }
                }
            }
        }
        for (uint32_t k = 0; k < on_count_[c.lane]; ++k) {  // one at a time
            const Car& u = cars_[on_[on_first_[c.lane] + k].car];
            if (&u == &c || u.doing != Arriving && u.doing != Departing || (in ? c.dwell <= 0 : c.u != 0) ||
                fabsf(u.s - c.s) > 9 * kBlock)
                continue;
            const bool begun = u.doing == Arriving ? u.dwell <= 0 : u.u > 0;
            if (begun || u.doing == Arriving && (&u < &c || !in)) c.dwell = (std::max)(c.dwell, .5f);
        }
    } else if (in && [&] {                                  // somebody sits in the way behind him
        for (uint32_t k = 0; k < on_count_[c.lane]; ++k) {
            const On& o = on_[on_first_[c.lane] + k];
            const float nose = o.s + shapes[cars_[o.car].kind].front;
            if (o.car != me && o.s < c.s && nose > t.s - b.rear - .6f * M && o.s - tail_of(cars_[o.car].kind) < c.s)
                return true;
        }
        return false;
    }()) {
        c.held += kStep;
        if (c.u >= x_all - .4f * M && c.held > 5) {                   // then not here
            bay_car_[c.bay] = -1;
            c.bay = -1;
            c.goal = -1;
            c.doing = Driving;
            c.held = 0;
            give_goal(c);
            return;
        }
    } else v = (in ? 1.15f : 1.7f) * M * clampf(.25f + (std::min)(c.u, x_all - c.u) / (.5f * kBlock), .25f, 1.f);
    if (v > 0 && (w.count || w.nfeet > 0)) {
        const float hx = sinf(c.yaw), hz = cosf(c.yaw), sign = in ? -1.f : 1.f;
        const float max_lon = b.base * .5f + (in ? b.rear : b.front) + 1.6f * M;
        for (int i = 0; w.things && i < w.count; ++i) {
            const auto& o = w.things[i];
            const float dx = o.x - c.x, dz = o.z - c.z;
            const float lon = (dx * hx + dz * hz) * sign, lat = fabsf(dx * hz - dz * hx);
            if (lon > 0 && lon < max_lon + (std::max)(o.front, o.rear) && lat < b.half + o.half + .4f * M) {
                v = 0;
                break;
            }
        }
        for (int i = 0; v > 0 && w.feet && i < w.nfeet; ++i) {
            const auto& f = w.feet[i];
            const float dx = f.x - c.x, dz = f.z - c.z;
            const float lon = (dx * hx + dz * hz) * sign, lat = fabsf(dx * hz - dz * hx);
            if (lon > 0 && lon < max_lon + f.r && lat < b.half + f.r + .4f * M) {
                v = 0;
                break;
            }
        }
    }
    const bool braking = v == 0 || v < c.v - .5f * M * kStep;
    const float old_x = c.rx, old_z = c.rz;
    c.u += (in ? -v : v) * kStep;
    const bool done = in ? c.u <= 0 : c.u >= x_all;
    c.u = clampf(c.u, 0.f, (std::max)(x_all, c.u));
    // y falls from off at u = 0 to nothing at the end; the car looks along the curve.
    const float u = c.u, sn = u < x_all * .5f ? u / radius : (std::max)(x_all - u, 0.f) / radius;
    const float turn = asinf(clampf(sn, -1.f, 1.f)), fall = radius * (1 - cosf(turn));
    const float y = (u < x_all * .5f ? off - fall : fall) + (in ? c.skew * clampf(u / x_all, 0.f, 1.f) : 0.f);
    uint32_t hint = 0;
    const Spot q = n.at(t.lane, t.s + u, hint);
    const float lx = -cosf(q.yaw), lz = sinf(q.yaw);
    c.rx = q.x + lx * y;
    c.rz = q.z + lz * y;
    c.yaw = q.yaw + turn;
    c.x = c.rx + sinf(c.yaw) * b.base * .5f;
    c.z = c.rz + cosf(c.yaw) * b.base * .5f;
    c.s = t.s + u + b.base;
    c.side = y - b.base * sinf(turn);
    c.rside = y;
    c.hint = 0;
    c.v = v;
    const float lock = atanf(b.base / radius);
    c.steer = ease(c.steer, v > 0 || c.dwell < .5f ? (u < x_all * .5f ? lock : -lock) : c.steer, 1.5f * kStep);
    c.wheel = std::fmod(c.wheel + (in ? -1.f : 1.f) * hypotf(c.rx - old_x, c.rz - old_z) / b.wheel, 2 * kPi);
    c.lamps = uint8_t((in ? LeftLamp : RightLamp) | (in && c.dwell <= 0 ? ReverseLamp : 0) | (braking ? BrakeLamp : 0) |
                      (lamps_needed(w) ? HeadLamp : 0));
    if (c.dwell > 0 || !done) return;
    if (in) {
        c.doing = Parked;
        c.lamps = 0;
        c.v = 0;
        c.steer = 0;
        c.npath = 0;
        c.dwell = 60 + 600 * dice_.unit();
    } else {
        c.doing = Driving;
        bay_car_[c.bay] = -1;
        c.bay = -1;
        c.side = 0;
        c.slide = 0;
        c.npath = 0;
        const Spot f = n.at(c.lane, c.s, c.hint);
        c.rx = f.x - sinf(f.yaw) * b.base;
        c.rz = f.z - cosf(f.yaw) * b.base;
    }
}

// ------------------------------------------------------------------------------------------------ coming and going
// How fast somebody may be going who is put down there: he can still pull up at the line, and behind whoever stands before him.
float Traffic::speed_from(const Scene& w, uint16_t lane, float s, int kind, float v) const {
    const Net& n = *net_;
    const Lane& l = n.lanes[lane];
    const auto before = [&](float gap, float his) { v = (std::min)(v, sqrtf(his * his + 2 * 1.8f * M * (std::max)(gap, 0.f))); };
    before(l.length - s - 4 * M, 0);
    // The crowd is still filling in when a district wakes up. Leave
    // braking room even if its crossing board is empty on this tick.
    for (int j = 0; j < l.ncross; ++j) {
        const Cover& strip = n.covers[n.cover_of[l.cross + j]];
        if (strip.s0 > s) before(strip.s0 - s - shapes[kind].front - 1.5f * M, 0);
    }
    for (const Car& u : cars_) if (u.doing != Nothing && u.lane == lane && u.s > s) before(u.s - tail_of(u.kind) - s - shapes[kind].front - 3 * M, u.v);
    uint32_t hint = 0;
    const Spot q = n.at(lane, s, hint);
    const float hx = sinf(q.yaw), hz = cosf(q.yaw);
    const auto thing = [&](const Obstacle& o) {
        const float dx = o.x - q.x, dz = o.z - q.z, d = dx * hx + dz * hz;
        if (d > 0 && fabsf(dx * hz - dz * hx) < 3 * M + (std::max)(o.half, o.front) + .1f * d) before(d - shapes[kind].front - (std::max)(o.rear, o.half) - 3 * M, 0);
    };
    for (int i = 0; i < w.count; ++i) thing(w.things[i]);
    for (const Obstacle& o : loose_) thing(o);
    return v;
}
// Would he who comes up behind have to stand on his brakes for one who is put down there?
bool Traffic::cuts_in(uint16_t lane, float s, int kind, float v) const {
    for (const Car& u : cars_) {
        if (u.doing == Nothing || u.doing == Parked) continue;
        float at = u.s;                                     // from the lane's beginning; below 0 he is still on his way into it, out of a junction maybe
        if (u.lane != lane) {
            at -= net_->lanes[u.lane].length;
            int k = 0;
            while (k < u.npath && u.path[k] != lane) at -= net_->lanes[u.path[k++]].length;
            if (k == u.npath) continue;
        }
        if (at > s) continue;
        const float faster = (std::max)(u.v - v, 0.f);
        if (s - tail_of(kind) - at - shapes[u.kind].front < 7 * M + u.v * 1.5f + faster * faster / (2 * 1.8f * M)) return true;
    }
    return false;
}

#include "driver_rounds.inl"
bool Traffic::spawn_driving(const Scene& w, bool anywhere) {
    if (near_lanes_.empty() || near_weight_.back() <= 0) return false;
    const Net& n = *net_;
    const float t = dice_.unit() * near_weight_.back();
    const size_t i = size_t(std::lower_bound(near_weight_.begin(), near_weight_.end(), t) - near_weight_.begin());
    const uint16_t lane = near_lanes_[(std::min)(i, near_lanes_.size() - 1)];
    const Lane& l = n.lanes[lane];
    int kind = pick_kind(w.hour, l.zone);
    if (w.hour >= 4.4f && w.hour <= 7.8f && l.rank <= 3 && l.zone != Port) {
        int milks = 0;
        for (const Car& u : cars_) milks += (u.doing != Nothing && u.kind == MilkFloat && !(n.lanes[u.lane].flags & Country));
        if (milks < 2 && dice_.unit() < .22f) kind = MilkFloat;
    } else if (w.hour >= 9.0f && w.hour <= 18.0f && (l.rank >= 4 || (l.flags & Enters)) && l.length > 26 * M) {
        int coaches = 0;
        for (const Car& u : cars_) coaches += (u.doing != Nothing && u.kind == Coach && !(n.lanes[u.lane].flags & Country));
        if (coaches < 2 && dice_.unit() < .14f) kind = Coach;
    }
    const Shape& b = shapes[kind];
    const float s =
        l.flags & Enters && dice_.unit() < .5f ? tail_of(kind) + 1 * M : dice_.between(tail_of(kind), l.length - 3 * M);
    if (l.length < length_of(kind) + 6 * M) return false;
    // Never create a car with any part of its body across the landing.
    for (int j = 0; j < l.ncross; ++j) {
        const Cover& strip = n.covers[n.cover_of[l.cross + j]];
        if (s + b.front + 2 * M > strip.s0 && s - tail_of(kind) - M < strip.s1) return false;
    }
    uint32_t hint = 0;
    const Spot q = n.at(lane, s, hint);
    if (hypotf(q.x - w.x, q.z - w.z) > set_.reach || !anywhere && !unseen(w, lane, s, kind, 45 * M)) return false;
    for (uint32_t k = 0; k < on_count_[lane]; ++k) {
        const On& o = on_[on_first_[lane] + k];
        const Car& u = cars_[o.car];
        if (o.s >= s ? o.s - tail_of(u.kind) - s - b.front < 7 * M
                     : s - tail_of(kind) - o.s - shapes[u.kind].front < 7 * M + u.v * 1.5f)
            return false;
    }
    for (int j = 0; j < w.count; ++j) if (hypotf(w.things[j].x - q.x, w.things[j].z - q.z) < 12 * M) return false;
    for (const Car& u : cars_)
        if (u.doing != Nothing && u.doing != Parked && hypotf(u.x - q.x, u.z - q.z) < 9 * M) return false;
    const float v = speed_from(w, lane, s, kind, (std::min)(l.speed * .7f, n.pace_at(lane, s, hint)));
    const int me = cuts_in(lane, s, kind, v) ? -1 : fresh();
    if (me < 0) return false;
    Car c;
    dress(c, kind);
    letter(c, w.hour, l.zone, q.x, q.z);
    c.lane = lane;
    c.s = s;
    c.hint = hint;
    c.doing = Driving;
    if (!give_goal(c)) return false;
    c.v = v;
    c.rx = q.x - sinf(q.yaw) * b.base;
    c.rz = q.z - cosf(q.yaw) * b.base;
    cars_[me] = c;
    plan(cars_[me], me);
    place_car(cars_[me]);
    ++on_count_[lane];                                      // the lists are this step's; keep the next one off
    --on_count_[lane];
    ++stats_.born;
    return true;
}
void Traffic::spawn_parked(const Scene& w, bool anywhere) {
    const Net& n = *net_;
    if (!n.bays.n) return;
    static const float day[][2] = {{0, .86f}, {6.5f, .84f},  {8.5f, .5f}, {12, .46f},
                                   {16, .5f}, {18.5f, .74f}, {21, .84f},  {24, .86f}};
    const float full = over_day(day, 8, w.hour);
    const int tries = anywhere ? int(n.bays.n) : 6;
    for (int k = 0; k < tries; ++k) {
        const int i = anywhere ? k : dice_.below(int(n.bays.n));
        const Bay& b = n.bays[i];
        const bool rank = b.kind == Stand && !(n.lanes[b.lane].flags & Country);
        if (bay_car_[i] >= 0 || (!rank && b.kind) || (!rank && stats_.parked >= int(set_.most * set_.standing))) continue;
        if (!rank && (mix(uint32_t(i) * 7919u ^ set_.seed) & 1023) > full * 1023) continue;
        if (rank) {
            // Keep at least one slot open at the rear of a taxi rank, and populate front slots first
            int occ = 0, total = 0;
            for (uint32_t j = n.bay_first[b.lane]; j < n.bay_first[b.lane + 1]; ++j) {
                const int bi = n.bay_of[j];
                if (n.bays[bi].kind != Stand) continue;
                ++total;
                if (bay_car_[bi] >= 0) ++occ;
            }
            if (occ >= (std::max)(1, total - 1)) continue;
        }
        uint32_t hint = 0;
        const Spot q = n.at(b.lane, b.s, hint);
        if (hypotf(q.x - w.x, q.z - w.z) > set_.reach * .85f || !anywhere && !unseen(w, b.lane, b.s + 2.6f * M, rank ? Cab : Hatch, 45 * M)) continue;
        if (!rider_space(w, q.x, q.z, q.yaw, Van, fabsf(b.off) + 3 * M)) continue;
        const int me = fresh();
        if (me < 0) return;
        Car c;
        if (rank) {
            dress(c, Cab);
            c.lane = b.lane;
            c.bay = int16_t(i);
            c.s = b.s + shapes[Cab].base;
            c.side = c.rside = c.want = b.off;
            c.doing = Serving;
            c.dwell = 35 + 75 * dice_.unit();
            const Spot f = n.at(b.lane, c.s, c.hint);
            c.rx = f.x - cosf(f.yaw) * c.side - sinf(f.yaw) * shapes[Cab].base;
            c.rz = f.z + sinf(f.yaw) * c.side - cosf(f.yaw) * shapes[Cab].base;
            cars_[me] = c;
            bay_car_[i] = int16_t(me);
            place_car(cars_[me]);
            continue;
        }
        const uint32_t s = mix(uint32_t(i) * 31u + 7u);      // the same car in front of the same house
        dress(c, s % 11 == 0 ? Van : s % 11 < 6 ? Hatch : s % 11 < 9 ? Saloon : EstateCar);
        c.seed = s;
        c.tint = paint(mix(s), c.kind);
        letter(c, w.hour, b.zone, q.x, q.z);
        c.lane = b.lane;
        c.bay = int16_t(i);
        c.doing = Arriving;
        c.u = 0;
        c.dwell = 0;
        cars_[me] = c;
        bay_car_[i] = int16_t(me);
        manoeuvre(cars_[me], me, Scene{});
        cars_[me].steer = 0;
        ++stats_.parked;
    }
}

static float minute_of(const Scene& w) { return w.minute >= 0 ? w.minute : w.hour * 60; }
void Traffic::buses(const Scene& w) {
    Net& n = *net_;
    // She has slept, or skipped a drive: those with a timetable are where the book has them now, once nobody sees it.
    const float now = minute_of(w);
    const bool leapt = hour_was_ >= 0 && fabsf(std::remainder(now / 60 - hour_was_, 24.f)) > .05f;
    hour_was_ = now / 60;
    for (Service& s : service_) {
        const Route& r = n.routes[s.route];
        if (leapt && s.turn >= 0) s.astray = s.car >= 0;
        if (s.astray && s.car >= 0 && !cars_[s.car].guest) {
            const Car& c = cars_[s.car];
            if (hidden(w, c.x, c.z, 45 * M)) remove(s.car);
        }
        if (s.car < 0) s.astray = false;
        if (s.turn >= 0 && s.car < 0) {                     // wherever the timetable has it
            if ((tick_ + uint32_t(s.turn) * 5) % 10) continue;
            const Book b = book(s, now);
            if (!b.there) continue;
            s.leg = int8_t(b.leg);
            s.at = share_of(s.route, b.leg, -1, b.share);
            if (b.leaves > 0) s.at -= 4 * M;                // its time has not come: before the pole, so that he pulls up and waits
        }
        const uint16_t* q = n.chains.at + r.lanes[s.leg];
        if (s.car >= 0) {
            const Car& c = cars_[s.car];
            float at = 0;
            for (int k = 0; k < c.chain; ++k) {
                const Lane& l = n.lanes[q[k]];
                if (q[k + 1] != l.left && q[k + 1] != l.right) at += l.length;
            }
            s.at = at + c.s;
            continue;
        }
        const bool late_night = w.hour > .5f && w.hour < 5.5f;
        const bool night = late_night && s.route != 0;      // route 0 keeps a reduced night-bus service through the small hours
        if (s.turn < 0 && s.wait > 0) { s.wait -= kStep; continue; }
        if (s.turn < 0) s.at += (std::min)(5.f * M * kStep, leg_length_[s.leg][s.route]);
        if (s.turn < 0 && s.at >= leg_length_[s.leg][s.route]) { s.leg ^= 1; s.at = 0; s.wait = (late_night ? 110 : 15) + (late_night ? 90 : 20) * dice_.unit(); continue; }
        if (s.turn < 0 && (night || (tick_ + uint32_t(s.route) * 7) % 10)) continue;
        // Is it near enough to be a bus?
        float at = s.at;
        int k = 0;
        for (; k < r.nlanes[s.leg]; ++k) {
            const Lane& l = n.lanes[q[k]];
            if (k + 1 < r.nlanes[s.leg] && (q[k + 1] == l.left || q[k + 1] == l.right)) continue;
            if (at < l.length) break;
            at -= l.length;
        }
        if (k >= r.nlanes[s.leg]) continue;
        const Lane& l = n.lanes[q[k]];
        const float body = length_of(BusK);
        if (l.kind != Road || l.length < body + 8 * M || !(l.flags & TakesBuses)) continue;
        at = clampf(at, tail_of(BusK) + .5f * M, l.length - shapes[BusK].front - 4 * M);
        uint32_t hint = 0;
        const Spot p = n.at(q[k], at, hint);
        const bool out = awake_ && s.turn >= 0 && (l.flags & Country || p.z < 60 * kBlock);
        if (!out && hypotf(p.x - w.x, p.z - w.z) > set_.reach * .97f || tick_ > 32 && !unseen(w, q[k], at, BusK, 60 * M)) continue;
        if (!rider_space(w, p.x, p.z, p.yaw, BusK, body)) continue;
        bool room = true;
        for (uint32_t j = 0; j < on_count_[q[k]]; ++j) {
            const On& o = on_[on_first_[q[k]] + j];
            const Car& u = cars_[o.car];
            if (o.s - tail_of(u.kind) < at + shapes[BusK].front + 6 * M &&
                o.s + shapes[u.kind].front > at - tail_of(BusK) - 6 * M - u.v * 1.5f)
                room = false;
        }
        for (const Car& u : cars_)
            if (u.doing != Nothing && u.doing != Parked && hypotf(u.x - p.x, u.z - p.z) < 11 * M) room = false;
        const float v = speed_from(w, q[k], at, BusK, (std::min)(s.turn >= 0 && book(s, now).leaves > 0 ? 1.5f * M : 6 * M, n.pace_at(q[k], at, hint)));
        const int me = room && !cuts_in(q[k], at, BusK, v) ? fresh() : -1;
        if (me < 0) continue;
        Car c;
        dress(c, BusK);
        if (s.turn >= 0) c.seed &= ~32u;                    // always the double-decker: she may want to sit upstairs
        letter(c, w.hour, l.zone, p.x, p.z);
        c.lane = q[k];
        c.chain = uint16_t(k);
        c.route = s.route;
        c.leg = s.leg;
        c.s = at;
        c.hint = hint;
        c.doing = Driving;
        c.skill = .92f;
        c.v = v;
        c.rx = p.x - sinf(p.yaw) * shapes[BusK].base;
        c.rz = p.z - cosf(p.yaw) * shapes[BusK].base;
        s.car = int16_t(me);
        cars_[me] = c;
        plan(cars_[me], me);
        place_car(cars_[me]);
        ++stats_.born;
        return;                                             // one a step: the lists do not know it yet
    }
}

void Traffic::populate(const Scene& w) {
    const Net& n = *net_;
    // At the start, and when she is suddenly somewhere else, the streets are full at once.
    const bool first = tick_ == 1, moved = !first && hypotf(w.x - at_x_, w.z - at_z_) > 12 * kBlock;
    at_x_ = w.x;
    at_z_ = w.z;
    if (hypotf(w.x - near_x_, w.z - near_z_) > 6 * kBlock || fabsf(w.hour - near_hour_) > .1f) {
        near_x_ = w.x;
        near_z_ = w.z;
        near_hour_ = w.hour;
        near_lanes_.clear();
        near_weight_.clear();
        float all = 0;
        everywhere_ = 0;
        for (uint32_t i = 0; i < n.lanes.n; ++i) {
            const Lane& l = n.lanes[i];
            if (l.kind != Road || l.flags & Country) continue;
            const float cars = density(l, w.hour) * l.length;
            everywhere_ += cars;
            const Point& a = n.points[l.first + l.count / 2];
            const float d = hypotf(a.x - w.x, a.z - w.z);
            if (d > set_.reach + l.length * .4f || l.length < 12 * M) continue;
            all += cars * (l.flags & Enters ? 2.2f : 1.f);  // most of it comes from outside
            near_lanes_.push_back(uint16_t(i));
            near_weight_.push_back(all);
        }
        wanted_ = all;
    }
    const int room = int(set_.most * (1 - set_.standing));
    stats_.wanted = (std::min)(int(wanted_ * set_.flow * (1 - .15f * w.rain)), room);
    stats_.elsewhere = (std::max)(0, int(everywhere_ - wanted_));
    int driving = 0, parked = 0;
    for (size_t i = 0; i < cars_.size(); ++i) {
        Car& c = cars_[i];
        if (c.doing == Nothing) { c.cool = (std::max)(0.f, c.cool - kStep); continue; }
        const float d = hypotf(c.x - w.x, c.z - w.z);
        if (c.doing == Parked) {
            ++parked;
            if (d > set_.reach * .93f && hidden(w, c.x, c.z, 45 * M)) { remove(int(i)); --parked; }
            continue;
        }
        ++driving;
        // Whoever drives in the country stays there while any of it can be seen from her.
        if (c.guest || awake_ && c.still < 240 && (n.lanes[c.lane].flags & Country || c.out || c.route >= 0 && c.z < 70 * kBlock)) continue;
        if (d > set_.reach * (c.blue ? 1.7f : 1.1f) && hidden(w, c.x, c.z, 60 * M) ||
            c.still > 240 && (c.doing == Driving || c.knocked) && hidden(w, c.x, c.z, 60 * M) || moved && d > set_.reach) {
            if (c.kept > 0) continue;
            if (c.still > 240) ++stats_.dissolved; else ++stats_.left;
            remove(int(i));
        }
    }
    stats_.parked = parked;
    if (first || moved) {
        if (moved) lists();
        spawn_parked(w, true);
        for (int k = 0; k < stats_.wanted * 8 && driving < stats_.wanted; ++k)
            if (spawn_driving(w, true)) {
                ++driving;
                lists();
            }
        return;
    }
    if ((tick_ & 3) == 0) spawn_parked(w, false);
    // One a step at most: the lists know nothing of him until the next. Into a jam nobody drives of his own free will.
    if (stats_.queued * 100 > driving * 58) return;
    for (int k = 0; k < 4 && driving < stats_.wanted; ++k) if (spawn_driving(w, false)) break;
    // Somebody comes out of his house and drives off.
    if (tick_ % 211 == 0) {
        const int i = dice_.below(int(cars_.size()));
        for (size_t k = 0; k < cars_.size(); ++k) {
            const int j = int((i + k) % cars_.size());
            Car& c = cars_[j];
            if (c.doing != Parked) continue;
            if (!give_goal(c)) break;
            c.doing = Departing;
            c.dwell = 2.5f;
            c.u = 0;
            break;
        }
    }
}

// ------------------------------------------------------------------------------------------------ a step
void Traffic::step(const Scene& seen) {
    if (!net_ || cars_.empty()) return;
    // At the wheel she is somewhere else in no time: what traffic gathers round runs two and a half seconds ahead of her.
    Scene w = seen;
    {
        const bool drives = w.count > 0 && w.things && !w.things[0].person;
        float x = drives ? w.things[0].vx * 2.5f : 0.f, z = drives ? w.things[0].vz * 2.5f : 0.f;
        const float d = hypotf(x, z), most = .33f * set_.reach;
        if (d > most) { x *= most / d; z *= most / d; }
        lead_x_ += (x - lead_x_) * .04f;
        lead_z_ += (z - lead_z_) * .04f;
        w.x += lead_x_;
        w.z += lead_z_;
    }
    Net& n = *net_;
    seen_ = w;
    seen_.things = nullptr;
    n.clock += kStep;
    n.run_lights(kStep);
    ++tick_;
    events_.clear();
    for (CrossBoard& x : n.cross) {
        x.come[0] = x.come[1] = 99;
        x.held = 0;
        x.relief = (std::max)(-20.f, x.relief - kStep);
    }
    her_way(w);
    if (tick_ % 6 == 0) for (float& p : plead_) p = (std::max)(0.f, p - 1.f);
    lists();
    // Nobody drives off the map before her eyes: an edge a turn, all of them at the start. Whichever way she looks: a head is quickly turned.
    Scene round_ = seen_;
    round_.cone = -2;
    for (int k = tick_ == 1 ? edges_ : (std::min)(edges_, 1); k > 0; --k) {
        const size_t g = (tick_ + size_t(k)) % size_t(edges_);
        edge_[g] = !unseen(round_, goals_[g].lane, n.lanes[goals_[g].lane].length, Lorry, 60 * M);
    }
    if (tick_ % 30 == 0) {
        for (float& s : slow_) s *= .86f;
        for (const Car& c : cars_) if (c.doing == Driving && c.still > 1) slow_[c.lane] += .9f;
    }
    if (tick_ % 6 == 0 && !goals_.empty()) solve(solving_ = (solving_ + 1) % int(goals_.size()));
    for (size_t i = 0; i < cars_.size(); ++i) {
        Car& c = cars_[i];
        if (c.doing != Driving) continue;
        if (c.scared > 0) c.scared -= kStep;
        if (c.calm) --c.calm;
        if (c.hoot && (c.hoot-- == 15 || c.hoot == 4)) say(Horn, int(&c - cars_.data()), .3f);
        if (c.leads) --c.leads;
        if ((tick_ + i) % 15 == 0 && c.goal >= 0 && c.goal < edges_ && edge_[size_t(c.goal)] && c.route < 0 && c.post < 0 && !c.blue && c.npath && c.path[c.npath - 1] == goals_[size_t(c.goal)].lane)
            give_goal(c);                                   // she looks where he meant to leave: somewhere else, then
        if (!c.npath || (tick_ + i) % 15 == 0 || c.swap) plan(c, int(i));
        // What he has come for.
        if (c.goal >= 0 && c.post < 0 && goals_[c.goal].exit != 1 && c.lane == goals_[c.goal].lane && c.bay < 0 &&
            c.route < 0 && c.trouble <= 0) {
            int best = -1;
            const bool yard = goals_[c.goal].exit == 2 || goals_[c.goal].exit == 3;
            const int kind = yard ? Stand : c.kind >= Van ? Goods : Row;
            for (uint32_t k = n.bay_first[c.lane]; k < n.bay_first[c.lane + 1] && (best < 0 || yard); ++k) {     // in a yard or rank, the furthest free bay
                const int b = n.bay_of[k];
                if (bay_car_[b] < 0 && n.bays[b].kind == kind &&
                    n.bays[b].s > c.s + c.v * c.v / (2 * 1.1f * M) + 4 * M &&
                    n.bays[b].s + (yard ? 0.f : 2.75f * kBlock) + shapes[c.kind].base + shapes[c.kind].front + 1.5f * M <
                        n.lanes[c.lane].length)
                    best = b;
            }
            if (best >= 0) { c.bay = int16_t(best); bay_car_[best] = int16_t(i);
            } else {
                c.goal = -1;
                c.out = 0;
                int end = -1;
                if (c.kind == Tractor && errand(Tractor, w, end) && goals_[size_t(out_goal_[end])].lane != c.lane) { c.goal = int16_t(out_goal_[end]); c.out = uint8_t(end); }
                else if (!give_goal(c) || c.lane == goals_[c.goal].lane)
                    for (size_t g = 0; g < goals_.size(); ++g)
                        if (goals_[g].exit == 1 && cost_[g * n.lanes.n + c.lane] != 0xFFFF) {
                            c.goal = int16_t(g);
                            break;
                        }
                plan(c, int(i));
            }
        }
        if (c.route >= 0) turn_back(c, int(i));
        if (c.route >= 0 && c.stop < 0) {
            const Route& r = n.routes[c.route];
            for (int k = 0; k < r.nstops[c.leg]; ++k) {
                const int s = n.chains[r.stops[c.leg] + k];
                if (n.stops[s].lane == c.lane && n.stops[s].s > c.s + 1 * M && c.next_stop != s + 1) {
                    // Out in the country only if somebody waits there or has rung the bell; some want to anyway.
                    const Stop& q = n.stops[s];
                    const bool last = k + 1 == r.nstops[c.leg] && closed(c.route, c.leg);
                    const bool hers = w.count && w.things && w.things[0].person && !c.guest && hypotf(w.things[0].x - q.x, w.things[0].z - q.z) < 4.5f * M;
                    if (q.place == kNowhere && !last && !c.rang && !hers && mix(c.id * 31u + uint32_t(s) * 7u + uint32_t(c.leg)) % 4) {
                        if (q.s - c.s < 34 * M) c.next_stop = int16_t(s + 1);
                        continue;
                    }
                    c.stop = int16_t(s);
                    break;
                }
            }
        }
    }
    for (size_t i = 0; i < cars_.size(); ++i) {
        Car& c = cars_[i];
        // Who has come to stand somewhere does not keep his leave for the junction beyond: they would all wait for him.
        if (c.doing != Driving || c.knocked) {
            while (c.nclaim && c.claim[c.nclaim - 1].at + shapes[c.kind].front < 0) --c.nclaim;
            if (!c.nclaim) c.holding = false;
        }
        if (c.doing == Driving) think(c, int(i), w);
        else if (c.knocked) { slide(c, int(i)); c.lamps = uint8_t(LeftLamp | RightLamp | (c.knocked == 1 ? BrakeLamp : 0)); }
        else if (c.doing == Serving) {
            c.v = c.a = 0;
            c.dwell -= kStep;
            c.still = 0;
            const bool bus = c.stop >= 0;
            c.brake = false;
            const bool rests = c.bay >= 0 && n.bays[c.bay].kind == Stand;
            const bool taxi_rank = rests && c.kind == Cab && !(n.lanes[c.lane].flags & Country);
            // Taxi rank: if a bay further ahead in the rank is free, move up to it!
            if (taxi_rank && tick_ % 10 == 0) {
                int ahead_bay = -1;
                float best_s = n.bays[c.bay].s;
                for (uint32_t k = n.bay_first[c.lane]; k < n.bay_first[c.lane + 1]; ++k) {
                    const int bi = n.bay_of[k];
                    if (n.bays[bi].kind == Stand && bay_car_[bi] < 0 && n.bays[bi].s > best_s) {
                        best_s = n.bays[bi].s;
                        ahead_bay = bi;
                    }
                }
                if (ahead_bay >= 0) {
                    bay_car_[c.bay] = -1;
                    c.bay = int16_t(ahead_bay);
                    bay_car_[ahead_bay] = int16_t(i);
                    c.doing = Driving;
                    c.dwell = 0;
                    continue;
                }
            }

            const bool dark = lamps_needed(w);
            c.lamps = uint8_t((bus ? c.dwell > 14 ? 0 : LeftLamp : rests ? 0 : LeftLamp | RightLamp) |
                              (dark && (!rests || taxi_rank) ? HeadLamp | (bus || c.kind == Coach ? CabinLamp : 0) : 0));
            if (bus && c.route >= 0) {                      // by the book: not before its time
                for (const Service& s : service_) {
                    if (s.car != int(i) || s.turn < 0) continue;
                    const Book b = book(s, minute_of(w));
                    const bool end = c.stop == terminus(c.route, c.leg);
                    if (end && c.leg && !b.there) {         // the last one of its day: empty, and home
                        if (c.dwell > 1) break;
                        if (n.halt[c.stop].bus == int(i)) n.halt[c.stop].bus = -1;
                        for (Service& q : service_) if (q.car == int(i)) q.car = -1;
                        say(DoorsShut, int(i), 0);
                        c.route = -1;
                        c.stop = -1;
                        c.guest = false;
                        c.dwell = 0;
                        give_goal(c);
                        break;
                    }
                    if (b.there && b.leg == c.leg && (end || b.share + .004f < share_of(c.route, c.leg, c.stop) && c.waited < 130))
                        c.dwell = (std::max)(c.dwell, end && b.leaves > 6 ? 15.f : 1.f);
                }
            }
            if (bus && n.halt[c.stop].boarding && c.dwell < 1 && c.waited < 30) c.dwell = 1;
            c.waited += kStep;
            if (c.dwell < 2 && c.trouble <= 0) c.lamps = uint8_t((c.lamps & ~LeftLamp) | RightLamp);
            if (c.staged && c.trouble <= 0) c.lamps &= uint8_t(~(LeftLamp | RightLamp));
            if (c.kept >= 0) { c.kept = (std::max)(0.f, c.dwell); c.lamps &= uint8_t(~(LeftLamp | RightLamp)); }
            if (c.blue) c.lamps |= BlueLamp;
            if (c.dwell > 0) continue;
            if (c.post >= 0) { c.blue = 0; c.post = c.kept = -1; c.goal = -1; give_goal(c); }
            if (bus && n.halt[c.stop].bus == int(i)) { n.halt[c.stop].bus = -1; say(DoorsShut, int(i), 0); }
            // Out again when somebody leaves a gap.
            bool free = true;
            for (uint32_t k = 0; k < on_count_[c.lane] && free; ++k) {
                const On& o = on_[on_first_[c.lane] + k];
                const Car& u = cars_[o.car];
                const float gap = c.s - tail_of(c.kind) - o.s - shapes[u.kind].front;
                if (o.car == int(i) || o.s > c.s + length_of(u.kind)) continue;
                if (o.s > c.s - tail_of(c.kind) || gap > 0 && gap < u.v * (c.dwell < -4 ? 1.4f : 2.8f) && u.v > .5f * M)
                    free = false;
            }
            if (!free) continue;
            c.doing = Driving;
            c.next_stop = int16_t(c.stop + 1);
            c.rang = false;
            c.over = 0;
            c.waited = 0;
            if (c.bay >= 0) {
                int end = -1;
                bay_car_[c.bay] = -1;
                c.bay = -1;
                c.goal = -1;
                c.out = 0;
                if (c.kind == Tractor && errand(Tractor, w, end)) { c.goal = int16_t(out_goal_[end]); c.out = uint8_t(end); }
                else give_goal(c);
            }
            c.stop = -1;
            plan(c, int(i));
        }
    }
    for (size_t i = 0; i < cars_.size(); ++i) {
        Car& c = cars_[i];
        if (c.doing != Driving && c.doing != Arriving && c.doing != Departing) continue;
        const Car before = c;
        if (c.doing == Driving) { lane_change(c, int(i)); move(c, int(i), w); }
        else if (c.doing == Arriving || c.doing == Departing) manoeuvre(c, int(i), w);
        keep_clear(c, before, w);
    }
    lists();
    buses(w);
    populate(w);
    country(w);
    troubles(w);
    // What the player's car or body ran into.
    if (w.count && w.things) {
        const Obstacle& p = w.things[0];
        for (size_t i = 0; i < cars_.size(); ++i) {
            Car& c = cars_[i];
            if (c.doing == Nothing) continue;
            const Shape& b = shapes[c.kind];
            const float dx = p.x - c.x, dz = p.z - c.z;
            if (dx * dx + dz * dz > 12 * M * 12 * M) continue;
            const float hx = sinf(c.yaw), hz = cosf(c.yaw), lon = dx * hx + dz * hz, lat = dz * hx - dx * hz;
            const float cs = fabsf(hx * sinf(p.yaw) + hz * cosf(p.yaw)),
                        sn = fabsf(hx * cosf(p.yaw) - hz * sinf(p.yaw)), len = (p.front + p.rear) * .5f;
            const float wl = cs * len + sn * p.half, ww = sn * len + cs * p.half;
            const float over =
                (std::min)(lon > 0 ? b.base * .5f + b.front + wl - lon : lon + b.base * .5f + b.rear + wl,
                           b.half + ww - fabsf(lat));
            if (over <= 0) continue;
            const float rx = p.vx - hx * c.v, rz = p.vz - hz * c.v,
                        close = -(rx * dx + rz * dz) / (std::max)(hypotf(dx, dz), 1.f);
            if (close > 1.2f * M) say(p.person ? Struck : Rammed, int(i), close);
            if (!p.person || close > 1.2f * M) c.scared = (std::max)(c.scared, p.person ? 0.f : 4.f);
        }
    }
    float speed = 0;
    stats_.driving = stats_.queued = 0;
    stats_.longest = 0;
    for (size_t i = 0; i < cars_.size(); ++i) {
        Car& c = cars_[i];
        if (c.doing == Nothing) { out_[i].doing = Nothing; continue; }
        publish(c, int(i));
        if (c.doing == Parked) continue;
        ++stats_.driving;
        speed += c.v;
        stats_.travelled += c.v * kStep;
        if (c.doing == Driving && c.v < .3f * M) {
            ++stats_.queued;
            stats_.longest = (std::max)(stats_.longest, c.still);
        }
        if (c.blue && c.doing == Driving && tick_ % 60 == 0) say(Siren, int(i), 1);
    }
    stats_.speed = stats_.driving ? speed / stats_.driving : 0.f;
}
Stats Traffic::stats() const { return stats_; }

Pose Traffic::pose(int slot, float t) const {
    const Vehicle& v = out_[slot];
    Pose p;
    const auto mix_ = [t](float a, float b) { return a + (b - a) * t; };
    p.x = mix_(v.was.x, v.now.x);
    p.y = mix_(v.was.y, v.now.y);
    p.z = mix_(v.was.z, v.now.z);
    p.yaw = v.was.yaw + turn_to(v.was.yaw, v.now.yaw) * t;
    p.pitch = mix_(v.was.pitch, v.now.pitch);
    p.wheel = v.was.wheel + turn_to(v.was.wheel, v.now.wheel) * t;
    p.steer = mix_(v.was.steer, v.now.steer);
    p.lean = mix_(v.was.lean, v.now.lean);
    p.dive = mix_(v.was.dive, v.now.dive);
    p.shutter = mix_(v.was.shutter, v.now.shutter);
    return p;
}

// ------------------------------------------------------------------------------------------------ what happens to them
void Traffic::explain(int slot, char* text, int size) const {
    const Car& c = cars_[slot];
    int n = snprintf(
        text, size_t(size),
        "#%u slot %d kind %d doing %d lane %d at %.1f of %.1f m side %.1f %.1f want %.1f v %.1f a %.1f why %d "
        "of %d waited %.0f%s%s%s goal %d route %d path",
        c.id, slot, c.kind, c.doing, c.lane, c.s / M, net_->lanes[c.lane].length / M, c.side / M, c.rside / M,
        c.want / M, c.v / M, c.a / M, c.why, c.whom, c.waited, c.holding ? " holding" : "", c.swap ? " swap" : "",
        c.bypass ? " bypass" : "", c.goal, c.route);
    for (int k = 0; k < c.npath && k < 6 && n < size; ++k) n += snprintf(text + n, size_t(size - n), " %d", c.path[k]);
    if (n < size) n += snprintf(text + n, size_t(size - n), " leave");
    for (int k = 0; k < c.nclaim && n < size; ++k)
        n += snprintf(text + n, size_t(size - n), " %d(%.1f #%u)", c.claim[k].lane, c.claim[k].at / M, c.claim[k].seq);
}
bool Traffic::take(int slot, Handover& out) {
    if (slot < 0 || slot >= int(cars_.size()) || cars_[slot].doing == Nothing) return false;
    const Car& c = cars_[slot];
    const float way = c.lamps & ReverseLamp ? -1.f : 1.f;
    out.pose = c.now;
    out.vx = (c.now.x - c.was.x) / kStep;
    out.vz = (c.now.z - c.was.z) / kStep;
    out.spin = turn_to(c.was.yaw, c.now.yaw) / kStep;
    if (hypotf(out.vx, out.vz) > c.v * 1.5f + 10) {
        out.vx = sinf(c.yaw) * c.v * way;
        out.vz = cosf(c.yaw) * c.v * way;
    }
    out.id = c.id;
    out.seed = c.seed;
    out.tint = c.tint;
    out.kind = c.kind;
    out.driver = c.doing != Parked;
    remove(slot);
    return true;
}
void Traffic::shot(int slot) {
    if (slot < 0 || slot >= int(cars_.size()) || cars_[slot].doing == Nothing) return;
    Car& c = cars_[slot];
    c.scared = 15;
    c.temper = (std::min)(1.f, c.temper + .3f);
    if (c.doing == Serving) c.dwell = 0;
    say(Startled, slot, 1);
}
void Traffic::alarm(float x, float z, float reach) {
    for (size_t i = 0; i < cars_.size(); ++i) {
        Car& c = cars_[i];
        if (c.doing != Driving && c.doing != Serving || hypotf(c.x - x, c.z - z) > reach) continue;
        if (c.scared <= 0) say(Startled, int(i), .6f);
        c.scared = (std::max)(c.scared, 10.f);
    }
}
void Traffic::hold(int slot, float seconds) {
    if (slot < 0 || slot >= int(cars_.size()) || cars_[slot].doing == Nothing || cars_[slot].post < 0) return;
    Car& c = cars_[slot];
    c.kept = (std::max)(0.f, seconds);
    if (c.doing == Serving) c.dwell = c.kept;
}
bool Traffic::there(int slot, uint32_t id) const {
    return slot >= 0 && slot < int(cars_.size()) && cars_[slot].id == id && cars_[slot].doing == Serving &&
           cars_[slot].post >= 0;
}
void Traffic::lamps(int slot, bool blue) {
    if (slot >= 0 && slot < int(cars_.size()) && cars_[slot].doing != Nothing) cars_[slot].blue = blue;
}
bool Traffic::driver_near(float x, float z, float reach, int& slot) const {
    float best = reach;
    slot = -1;
    for (size_t i = 0; i < cars_.size(); ++i)
        if (cars_[i].doing != Nothing) {
            const float d = hypotf(cars_[i].x - x, cars_[i].z - z);
            if (d < best) { best = d; slot = int(i); }
        }
    return slot >= 0;
}
int Traffic::aim(float x, float z, float& at) {
    const Net& n = *net_;
    if (goals_.empty()) return -1;
    int spot = -1;
    float best = 1e30f, side = 0;
    for (uint32_t i = 0; i < n.lanes.n; ++i) {
        const Lane& l = n.lanes[i];
        if (l.kind != Road) continue;
        const float s = n.nearest(i, x, z, side);
        uint32_t h = 0;
        const Spot q = n.at(i, s, h);
        const float d = hypotf(q.x - x, q.z - z);
        if (d < best) { best = d; spot = int(i); }
    }
    if (spot < 0) return -1;
    // One of the spare goals nobody is on his way to.
    int g = int(goals_.size()) - kSpare;
    for (int k = 0; k < kSpare; ++k) {
        bool taken = false;
        for (const Car& c : cars_) taken |= c.doing != Nothing && c.post >= 0 && c.goal == g;
        if (!taken || k + 1 == kSpare) break;
        ++g;
    }
    goals_[g] = {uint16_t(spot), 0, 0.f};
    solve(g);
    at = (std::max)(n.nearest(uint32_t(spot), x, z, side), 8 * M);
    return g;
}
bool Traffic::send(int slot, float x, float z, bool blue) {
    if (slot < 0 || slot >= int(cars_.size()) || cars_[slot].doing == Nothing || cars_[slot].doing == Parked) return false;
    float at = 0;
    const int g = aim(x, z, at);
    if (g < 0 || cost_[size_t(g) * net_->lanes.n + cars_[slot].lane] == 0xFFFF) return false;
    Car& c = cars_[slot];
    c.goal = int16_t(g);
    c.post = at;
    c.tx = x;
    c.tz = z;
    c.halt_at = 0;
    c.kept = -1;
    c.blue = blue;
    if (c.bay >= 0 && bay_car_[c.bay] == slot) bay_car_[c.bay] = -1;
    c.bay = -1;
    if (c.doing == Serving) { c.doing = Driving; c.waited = 0; }
    plan(c, slot);
    return true;
}
int Traffic::make_room(float x, float z, float reach) {
    int gone = 0;
    for (size_t i = 0; i < cars_.size(); ++i) {
        const Car& c = cars_[i];
        if (c.doing == Nothing || c.guest || hypotf(c.x - x, c.z - z) > reach + .5f * length_of(c.kind)) continue;
        remove(int(i));
        ++gone;
    }
    return gone;
}
int Traffic::summon(int kind, float x, float z) {
    if (kind < Police || kind > FireEngine && kind != Wrecker || goals_.empty()) return -1;
    const Net& n = *net_;
    // From a lane some twenty seconds of driving away, where nobody looks.
    float post = 0;
    const int g = aim(x, z, post);
    if (g < 0) return -1;
    Car probe;
    probe.kind = uint8_t(kind);
    probe.goal = int16_t(g);
    int from = -1;
    float at = 0, worst = 1e30f;
    for (uint32_t i = 0; i < n.lanes.n; ++i) {
        const Lane& l = n.lanes[i];
        const uint16_t c = cost_[size_t(g) * n.lanes.n + i];
        if (l.kind != Road || l.length < length_of(kind) + 14 * M || c == 0xFFFF || c < 60 || on_count_[i]) continue;
        const Point& p = n.points[l.first + l.count / 2];
        if (near_x_ < 1e29f && hypotf(p.x - near_x_, p.z - near_z_) > set_.reach * 1.2f) continue;
        // By the road, not by the crow: cost is in tenths of a second at an everyday pace.
        const float d = fabsf(float(c) - 210.f) + (l.rank < 2 ? 60.f : 0.f) + (hidden(seen_, p.x, p.z, 60 * M) ? 0.f : 900.f);
        // Half a lane is too short to change to the one beside it: he would take what this one offers, and go round the block.
        bool aside = false;
        if (d < worst) onward(probe, uint16_t(i), aside);
        if (d < worst && !aside) { worst = d; from = int(i); at = l.length * .5f; }
    }
    const int me = from >= 0 ? fresh() : -1;
    if (me < 0) return -1;
    Car c;
    dress(c, kind);
    c.blue = kind != Wrecker;
    c.skill = 1.1f;
    c.gap = .9f;
    c.lane = uint16_t(from);
    c.s = at;
    c.goal = int16_t(g);
    c.post = post;
    c.tx = x;
    c.tz = z;
    c.doing = Driving;
    c.v = (std::min)(n.lanes[from].speed * .8f, sqrtf(2 * 3.5f * M * (n.lanes[from].length - at - 4 * M)));
    const Spot q = n.at(c.lane, c.s, c.hint);
    c.rx = q.x - sinf(q.yaw) * shapes[kind].base;
    c.rz = q.z - cosf(q.yaw) * shapes[kind].base;
    cars_[me] = c;
    plan(cars_[me], me);
    place_car(cars_[me]);
    publish(cars_[me], me);
    ++stats_.born;
    return me;
}
} }
