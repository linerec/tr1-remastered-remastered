// Inside city_traffic.cpp: the country south of the city (laras_home/city/country.py laid its lanes). Whoever drives there
// is a real car on all of the road for as long as she is within sight of any of it, so nobody has to appear or vanish on an
// open road: they come out of the town, stand in a yard for a while, and go home again. And the bus with a timetable.

namespace {
constexpr float kAwake = 235 * kBlock;                  // nearer to the A37 than this and it lives
// Drivers on it at an hour of an ordinary day; Saturdays and Sundays people go to the sands instead of to work.
const float kDrivers[][2] = {{0, .5f}, {3.5f, .4f}, {5.2f, 2.f}, {6.8f, 5.f},  {8.2f, 11.f}, {9.4f, 7.5f}, {11, 6.5f},
                             {13, 7.f}, {15, 7.f},   {17.3f, 11.f}, {18.6f, 7.f}, {20.5f, 4.f}, {22.5f, 2.f}, {24, .5f}};
const float kTrippers[][2] = {{0, .7f}, {3.5f, .3f}, {7, 1.f}, {9, 3.f}, {10.6f, 8.f}, {12.5f, 10.f}, {15, 10.f},
                              {17, 9.f}, {19, 5.f},  {21, 3.f}, {23, 1.5f}, {24, .7f}};
}

// ------------------------------------------------------------------------------------------------ what there is
void Traffic::survey() {
    const Net& n = *net_;
    out_goal_.assign(Ends, -1);
    out_at_.clear();
    sight_.clear();
    sight_first_.assign(n.lanes.n, -1);
    for (const End& e : n.ends) {
        out_goal_[e.kind] = int(goals_.size());
        goals_.push_back({e.lane, 2, 0.f});
    }
    if (!n.ends.n) return;
    for (uint32_t i = 0; i < n.lanes.n; ++i) {
        const Lane& l = n.lanes[i];
        if (!(l.flags & Country) || l.kind != Road) continue;
        uint32_t h = 0;
        for (float s = 0; s < l.length; s += 9 * kBlock) {
            const Spot q = n.at(i, s, h);
            out_at_.push_back({q.x, q.z});
        }
        // How far one sees along the road, every ten metres: over the ground, and past hedges and trees.
        if (l.facing < 0) continue;
        sight_first_[i] = int(sight_.size());
        for (float s = 0; s < l.length; s += 10 * M) {
            uint32_t a = 0, b = 0;
            const Spot eye = n.at(i, s, a);
            const float ey = n.road(eye.x, eye.z) + 490;
            float d = 20 * M;
            for (; d < 420 * M && s + d < l.length; d += 12 * M) {
                const Spot to = n.at(i, s + d, b);
                const float ty = n.road(to.x, to.z) + 470, len = hypotf(to.x - eye.x, to.z - eye.z);
                const int k = (std::max)(2, int(len / 1400.f));
                bool open = true;
                for (int j = 1; j < k && open; ++j) {
                    const float t = float(j) / k, x = eye.x + (to.x - eye.x) * t, z = eye.z + (to.z - eye.z) * t;
                    if (z >= 0) continue;
                    float up = n.height(x, z);
                    if (n.land) {
                        const country::Field& f = *n.land;
                        const int u = int(((x + kWest) / 1024.f - f.x0) * f.sub + .5f), v = int(((z + kSouth) / 1024.f - f.z0) * f.sub + .5f);
                        if (u >= 0 && v >= 0 && u < f.nx && v < f.nz) {
                            const uint8_t what = f.kind[size_t(u) * f.nz + v];
                            up += what == country::Hedge ? 900.f : what == country::House || what == country::Wood ? 4000.f : what == country::Barley ? 350.f : 0.f;
                            if (f.h[size_t(u) * f.nz + v] == country::OWN) up += 700.f;
                        }
                    }
                    open = up < ey + (ty - ey) * t;
                }
                if (!open) break;
            }
            sight_.push_back(s + d >= l.length ? l.length - s + 80 * M : d);       // and a little past the turning there
        }
    }
}
float Traffic::sight(const Car& c) const {
    const int first = sight_first_[c.lane];
    if (first < 0) return 0;
    const Lane& l = net_->lanes[c.lane];
    return sight_[size_t(first + (std::min)(int((std::max)(c.s, 0.f) / (10 * M)), int((l.length - 1.f) / (10 * M))))];
}

// ------------------------------------------------------------------------------------------------ past a slow one
// Is there road enough to get by the car in front, as far as he can see?
bool Traffic::may_pass(const Car& c, const Car& u, float gap, float own, const Scene& w) const {
    const Net& n = *net_;
    const Lane& l = n.lanes[c.lane];
    const float fast = (std::min)(own * 1.1f, u.v + 9 * M), more = fast - u.v;
    // Where the double line is (LAND: laras_home/shire, level blocks north): both tight bends, the lighthouse's end and the whole ridge.
    static const float kDouble[][2] = {{92, 131}, {205, 282}, {357, 469}};
    if (more < 2.5f * M || u.a > .35f * M) return false;       // nor one who is only just getting going
    const float over = gap + length_of(u.kind) + length_of(c.kind) + 6 * M, time = over / (.85f * more) + 1.2f, run = u.v * time + over;
    if (l.length - c.s < run + 14 * M) return false;
    const float z0 = c.z / kBlock + 488, z1 = z0 + (cosf(c.yaw) > 0 ? 1.f : -1.f) * run / kBlock;
    for (const auto& d : kDouble) if ((std::max)(z0, z1) > d[0] && (std::min)(z0, z1) < d[1]) return false;
    const float reach = (run + time * .82f * l.speed + 12 * M) * (1.04f - .24f * c.temper);      // some see a gap where others see a bend
    if (sight(c) < (std::min)(reach, 330 * M)) return false;
    for (uint32_t k = 0; k < on_count_[c.lane]; ++k) {      // room before him, and nobody else out there already
        const On& o = on_[on_first_[c.lane] + k];
        const Car& v = cars_[o.car];
        if (v.id == u.id || v.id == c.id) continue;
        if (o.lo < -.55f * kBlock && fabsf(o.s - c.s) < 60 * M) return false;
        if (o.s > u.s && o.s - tail_of(v.kind) - u.s - shapes[u.kind].front < length_of(c.kind) + 13 * M + (std::max)(0.f, u.v - v.v) * 3) return false;
    }
    const float here = n.lanes[l.facing].length * (1 - c.s / l.length);
    for (uint32_t k = 0; k < on_count_[l.facing]; ++k) {
        const On& o = on_[on_first_[l.facing] + k];
        const float d = here - o.s;
        if (d > -12 * M && d < run + time * (cars_[o.car].v + 2 * M) + 20 * M) return false;
    }
    for (int i = 0; i < w.count; ++i) {
        const Obstacle& o = w.things[i];
        if (hypotf(o.x - c.x, o.z - c.z) > reach) continue;
        float side = 0;
        const float s = n.nearest(c.lane, o.x, o.z, side), v = hypotf(o.vx, o.vz);
        if (s > c.s && s - c.s < run + time * v + 20 * M && side < -.1f * kBlock && side > -3.4f * kBlock) return false;
    }
    return true;
}
// The one he is passing: is he past, or had he better drop back?
void Traffic::passing(Car& c, float own) {
    const Net& n = *net_;
    const Lane& l = n.lanes[c.lane];
    const Car* u = nullptr;
    for (uint32_t k = 0; k < on_count_[c.lane]; ++k) {
        const Car& v = cars_[on_[on_first_[c.lane] + k].car];
        if (v.id == c.over) u = &v;
    }
    if (!u || l.facing < 0) { c.over = 0; return; }
    const float past = c.s - tail_of(c.kind) - u->s - shapes[u->kind].front;
    if (past > 4 * M + .25f * u->v) { c.over = 0; return; }
    const float left = -past + 5 * M, time = left / (std::max)(own * 1.1f - u->v, 1.5f * M), here = n.lanes[l.facing].length * (1 - c.s / l.length);
    if (c.s - u->s > -.5f * length_of(u->kind) && past > -1.2f * length_of(c.kind)) return;     // nearly past: on, not back
    if (l.length - c.s < u->v * time + left + 4 * M) { c.over = 0; c.tail = -6; return; }      // he has put his foot down, and here comes the bend
    for (uint32_t k = 0; k < on_count_[l.facing]; ++k) {
        const On& o = on_[on_first_[l.facing] + k];
        const float d = here - o.s;
        if (d > 0 && d < (own + cars_[o.car].v) * time + 8 * M) { c.over = 0; c.tail = -6; return; }
    }
}

// ------------------------------------------------------------------------------------------------ who is about
float Traffic::drivers(const Scene& w) const {
    const bool free = w.day == 0 || w.day == 6;
    const bool summer = w.month >= 5 && w.month <= 8;
    float q = over_day(free ? kTrippers : kDrivers, free ? 12 : 14, w.hour);
    if (free) q *= summer ? 1.15f : .7f;
    if (w.month == 7) q *= 1.12f;
    return q * (1 - .25f * w.rain) * (1 - .6f * w.snow) * (std::min)(set_.flow, 1.5f);
}
// There is no way round the bus where it waits at the manor, and whoever lives here knows when that is.
bool Traffic::gate_taken(float from, float to) const {
    const Times* out = nullptr;
    const Times* back = nullptr;
    for (const Times& t : net_->times) (t.leg ? back : out) = &t;
    if (!out || !back) return false;
    const float rest = back->first - out->first - out->runs + 22;        // on an empty road it is there before its time
    for (int k = 0; k < back->count; ++k) {
        const float leaves = back->first + back->every * float(k);
        if (from < leaves && to > leaves - rest) return true;
    }
    return false;
}
// Where to, and in what. The road's yards take what can turn in them.
bool Traffic::errand(int kind, const Scene& w, int& end) {
    const float h = w.hour;
    const bool work = h > 7 && h < 18 && w.day != 0, fine = w.rain < .3f && w.snow < .2f, warm = w.month >= 4 && w.month <= 9;
    float p[Ends] = {};
    if (kind == Tractor) { p[FarmEnd] = 1; p[LightEnd] = 1.4f; }
    else if (kind == Coach || kind == BusK || kind == Lorry) p[GateEnd] = 1;
    else {
        p[GateEnd] = kind == MilkFloat || kind == Van ? 4.f : 2.4f;
        p[SandsEnd] = kind == MilkFloat ? .5f : h > 8 && h < 21 ? (fine ? (warm ? 4.f : 1.8f) : .6f) : .3f;
        p[FarmEnd] = work ? (kind == Van ? 2.2f : .8f) : .4f;
        p[LightEnd] = h > 9 && h < 19 ? (fine ? 1.2f : .4f) : .1f;
        p[LaybyEnd] = kind <= EstateCar && h > 9 && h < 21 ? .7f : 0.f;
    }
    // It is some twenty-eight of the town's minutes from there to the gate; at the very start they are on the way already.
    if (gate_taken(h * 60 + (tick_ < 3 ? 0.f : 20.f), h * 60 + 36)) p[GateEnd] = 0;
    float all = 0;
    end = -1;
    for (int k = 1; k < Ends; ++k) {
        if (out_goal_[k] < 0 || p[k] <= 0) continue;
        all += p[k];
        if (dice_.unit() * all < p[k]) end = k;
    }
    return end > 0;
}
int Traffic::out_kind(const Scene& w) {
    const float h = w.hour;
    const bool work = h > 7 && h < 18 && w.day != 0;
    float p[Kinds] = {};
    p[Hatch] = 30; p[Saloon] = 24; p[EstateCar] = 13; p[Cab] = h > 21 || h < 2 ? 14.f : 3.f;
    p[Van] = work ? 14.f : 3.f; p[Lorry] = work ? 4.f : 0.f;
    p[MilkFloat] = h > 4.4f && h < 7.6f && !milk_ ? 60.f : 0.f;
    p[Coach] = h > 9.2f && h < 17.5f && w.day != 1 ? (w.month == 7 ? 14.f : w.month == 5 || w.month == 6 || w.month == 8 ? 5.f : 1.8f) : 0.f;
    float all = 0;
    for (float q : p) all += q;
    float t = dice_.unit() * all;
    for (int k = 0; k < Kinds; ++k) if ((t -= p[k]) < 0) return k;
    return Hatch;
}
bool Traffic::put_out(const Scene& w, uint16_t lane, float s, int kind, int end, bool anywhere) {
    const Net& n = *net_;
    const Lane& l = n.lanes[lane];
    if (l.length < length_of(kind) + 6 * M) return false;
    s = clampf(s, tail_of(kind) + .5f * M, (std::max)(l.length - shapes[kind].front - (anywhere ? 2 : 16) * M, tail_of(kind) + .5f * M));
    uint32_t hint = 0;
    const Spot q = n.at(lane, s, hint);
    if (!anywhere && !unseen(w, lane, s, kind, 90 * M)) return false;
    for (int j = 0; j < w.count; ++j) if (hypotf(w.things[j].x - q.x, w.things[j].z - q.z) < 16 * M) return false;
    for (const Car& u : cars_) if (u.doing != Nothing && u.doing != Parked && hypotf(u.x - q.x, u.z - q.z) < length_of(u.kind) + length_of(kind) + 5 * M + u.v) return false;
    const float v = speed_from(w, lane, s, kind, (std::min)((std::min)(l.speed * .75f, shapes[kind].top * .9f), n.pace_at(lane, s, hint)));
    const int me = !anywhere && cuts_in(lane, s, kind, v) ? -1 : fresh();
    if (me < 0) return false;
    Car c;
    dress(c, kind);
    c.lane = lane;
    c.s = s;
    c.hint = hint;
    c.doing = Driving;
    c.out = uint8_t((std::max)(end, 0));
    if (end > 0) c.goal = int16_t(out_goal_[end]);
    else if (!give_goal(c)) return false;
    if (cost_[size_t(c.goal) * n.lanes.n + lane] == 0xFFFF) return false;
    c.v = v;
    c.rx = q.x - sinf(q.yaw) * shapes[kind].base;
    c.rz = q.z - cosf(q.yaw) * shapes[kind].base;
    cars_[me] = c;
    plan(cars_[me], me);
    place_car(cars_[me]);
    ++stats_.born;
    return true;
}
void Traffic::country(const Scene& w) {
    const Net& n = *net_;
    if (out_at_.empty()) return;
    const bool was = awake_, jump = hypotf(w.x - out_x_, w.z - out_z_) > 12 * kBlock || tick_ == 1;
    out_x_ = w.x;
    out_z_ = w.z;
    if (jump || tick_ % 30 == 0) {
        float best = 1e30f;
        for (const auto& p : out_at_) best = (std::min)(best, hypotf(p.first - w.x, p.second - w.z));
        awake_ = best < kAwake + (was ? 8 * kBlock : 0.f);
    }
    if (!awake_) return;
    int count = 0;
    milk_ = false;
    const Car* tractor = nullptr;
    for (const Car& c : cars_) {
        if (c.doing == Nothing) continue;
        if (c.kind == Tractor) tractor = &c;
        const bool here = (n.lanes[c.lane].flags & Country) != 0;
        if (!here && !c.out || c.route >= 0) continue;
        milk_ |= c.kind == MilkFloat;
        count += c.kind != Tractor && !(c.doing == Serving && c.bay >= 0) && c.trouble <= 0;
    }
    stats_.country = count;
    const float want = drivers(w);
    if (!was || jump) {                                     // (after a jump the picture is a new one: nobody saw it empty)
        // The road as it has been all day: some here, some there, one or two in the yards.
        for (int tries = 0; tries < 60 && count < int(want + .5f); ++tries) {
            const End& e = n.ends[uint32_t(dice_.below(int(n.ends.n)))];
            const auto& p = out_at_[size_t(dice_.below(int(out_at_.size())))];
            int lane = -1;
            float best = 1e30f, side = 0;
            for (uint32_t i = 0; i < n.lanes.n; ++i) {
                const Lane& l = n.lanes[i];
                if (!(l.flags & Country) || l.kind != Road || l.flags & Yard || l.rank < 3) continue;
                const Point& a = n.points[l.first + l.count / 2];
                const float d = hypotf(a.x - p.first, a.z - p.second) - l.length * .5f;
                if (d < best || d < 0 && dice_.unit() < .5f) { best = d; lane = int(i); }
            }
            (void)e;
            if (lane < 0) break;
            const float s = n.nearest(uint32_t(lane), p.first, p.second, side);
            const int kind = out_kind(w);
            int end = -1;
            // Towards the gate he is bound for a yard, towards the city for home.
            const bool away = cost_[size_t(out_goal_[GateEnd]) * n.lanes.n + uint32_t(lane)] < 0xFFFF &&
                              n.points[n.lanes[lane].first].z > n.points[n.lanes[lane].first + n.lanes[lane].count - 1].z;
            if (away && !errand(kind, w, end)) continue;
            if (put_out(w, uint16_t(lane), s, kind, end, jump)) { ++count; lists(); }
        }
    }
    // The farm has one tractor. It has all day.
    if (!tractor && w.hour > 7 && w.hour < 17.5f && w.day != 0 && (jump || !was || tick_ % 600 == 0) && out_goal_[FarmEnd] >= 0) {
        const uint16_t yard = goals_[size_t(out_goal_[FarmEnd])].lane;
        if (put_out(w, yard, n.lanes[yard].length * .5f, Tractor, LightEnd, jump)) { lists(); return; }
    }
    // A bus stands in the turning place at the gate, and nobody gets by it: whoever is on his way there and not on the last
    // piece of road thinks of something else to do.
    if (tick_ % 30 == 7 && out_goal_[GateEnd] >= 0) {
        const uint16_t loop = goals_[size_t(out_goal_[GateEnd])].lane;
        bool bus = false;
        for (const Car& c : cars_) bus |= c.doing == Serving && c.route >= 0 && c.lane == loop;
        if (bus) for (size_t i = 0; i < cars_.size(); ++i) {
            Car& c = cars_[i];
            int end = -1;
            if (c.doing != Driving || c.out != GateEnd || c.lane == loop || n.links[n.lanes[c.lane].next] == loop || c.nclaim || c.route >= 0) continue;
            if (!errand(c.kind, w, end) || end == GateEnd || cost_[size_t(out_goal_[end]) * n.lanes.n + c.lane] == 0xFFFF) continue;
            c.goal = int16_t(out_goal_[end]);
            c.out = uint8_t(end);
            plan(c, int(i));
        }
    }
    if (tick_ % 20 || count >= int(want + .5f)) return;
    // Somebody in the town remembers that he has something to do out here.
    const int kind = out_kind(w);
    int end = -1;
    if (!errand(kind, w, end)) return;
    const uint16_t* cost = cost_.data() + size_t(out_goal_[end]) * n.lanes.n;
    if (kind != MilkFloat && kind != Coach) {
        int best = -1;
        uint32_t least = 1700;
        for (size_t i = 0; i < cars_.size(); ++i) {
            const Car& c = cars_[i];
            if (c.doing != Driving || c.kind != kind || c.route >= 0 || c.post >= 0 || c.out || c.bay >= 0 || c.blue || c.goal < 0 || c.nclaim || c.trouble > 0 || n.lanes[c.lane].flags & Country) continue;
            if (cost[c.lane] < least) { least = cost[c.lane]; best = int(i); }
        }
        if (best >= 0) {
            cars_[best].goal = int16_t(out_goal_[end]);
            cars_[best].out = uint8_t(end);
            cars_[best].npath = 0;
            cars_[best].swap = false;
            plan(cars_[best], best);
            return;
        }
    }
    // Nobody near: one comes down the last streets of the town, unseen.
    for (int tries = 0; tries < 12; ++tries) {
        const uint32_t i = uint32_t(dice_.below(int(n.lanes.n)));
        const Lane& l = n.lanes[i];
        if (l.kind != Road || l.flags & Country || l.rank < 3 || cost[i] == 0xFFFF || cost[i] > 1500) continue;
        const Point& a = n.points[l.first + l.count / 2];
        if (a.z > 130 * kBlock) continue;
        if (put_out(w, uint16_t(i), dice_.between(0, l.length), kind, end, false)) return;
    }
}

// ------------------------------------------------------------------------------------------------ it will not go on
void Traffic::troubles(const Scene& w) {
    const Net& n = *net_;
    int now = 0;
    for (size_t i = 0; i < cars_.size(); ++i) {
        Car& c = cars_[i];
        if (c.doing == Nothing || c.trouble <= 0) continue;
        ++now;
        if (c.doing != Serving) continue;
        if (!c.staged && (tick_ + i * 7) % 260 == 0) say(Cranks, int(i), 0);
        if (c.dwell < .1f) { say(Cranks, int(i), 1); c.trouble = 0; c.mended = true; }
    }
    if (now || tick_ % 90 || trouble_wait_ > 0 && (trouble_wait_ -= 3) > 0) return;
    if (!awake_ && dice_.unit() < .6f) return;
    // About one in twenty minutes of play. On a straight piece with some road before and behind it.
    const size_t from = size_t(dice_.below(int(cars_.size())));
    for (size_t k = 0; k < cars_.size(); ++k) {
        Car& c = cars_[(from + k) % cars_.size()];
        const Lane& l = n.lanes[c.lane];
        if (c.doing != Driving || c.route >= 0 || c.blue || c.post >= 0 || c.over || c.mended || c.kind == Tractor || c.kind == Coach || l.kind != Road || l.flags & Yard ||
            l.length - c.s < 75 * M || c.s < 45 * M || l.over < 2.6f * kBlock || c.v < 5 * M || c.bay >= 0)
            continue;
        if (!(l.flags & Country) && (l.rank < 3 || l.left >= 0)) continue;
        c.trouble = 1;
        trouble_wait_ = dice_.between(700, 1700);
        break;
    }
    (void)w;
}
bool Traffic::fail(int slot) {
    if (slot < 0 || slot >= int(cars_.size())) return false;
    Car& c = cars_[size_t(slot)];
    if (c.doing != Driving || c.route >= 0 || c.blue || c.trouble > 0 || net_->lanes[c.lane].kind != Road) return false;
    c.trouble = 1;
    c.halt_at = 0;
    return true;
}
int Traffic::stall(int kind, uint32_t seed, uint32_t tint, float x, float z) {
    const Net& n = *net_;
    int lane = -1;
    float best = 12 * M, s = 0, side = 0;
    for (uint32_t i = 0; i < n.lanes.n; ++i) {
        const Lane& l = n.lanes[i];
        if (l.kind != Road || l.flags & Yard || l.length < length_of(kind) + 30 * M) continue;
        uint32_t h = 0;
        const float at = n.nearest(i, x, z, side);
        const Spot q = n.at(i, at, h);
        const float d = hypotf(q.x - x, q.z - z);
        if (side < -1 * M || d >= best) continue;               // its verge is on the left
        best = d; lane = int(i); s = at;
    }
    if (lane < 0) return -1;
    const Lane& l = n.lanes[lane];
    s = clampf(s, tail_of(kind) + 2 * M, l.length - shapes[kind].front - 20 * M);
    uint32_t hint = 0;
    const Spot q = n.at(uint16_t(lane), s, hint);
    if (tick_ > 2 && !hidden(seen_, q.x, q.z, 60 * M)) return -1;
    for (const Car& u : cars_) if (u.doing != Nothing && hypotf(u.x - q.x, u.z - q.z) < length_of(u.kind) * .5f + length_of(kind) + 2 * M) return -1;
    const int me = fresh();
    if (me < 0) return -1;
    Car c;
    dress(c, kind);
    c.seed = seed;
    c.tint = tint;
    c.lane = uint16_t(lane);
    c.s = s;
    c.hint = hint;
    if (!give_goal(c)) return -1;
    c.side = c.rside = c.want = l.flags & Country ? l.kerb + .95f * kBlock - shapes[kind].half : (std::max)(l.kerb - shapes[kind].half - .1f * M, 0.f);
    c.rx = q.x - cosf(q.yaw) * c.side - sinf(q.yaw) * shapes[kind].base;
    c.rz = q.z + sinf(q.yaw) * c.side - cosf(q.yaw) * shapes[kind].base;
    c.doing = Serving;
    c.dwell = 1e9f;
    c.trouble = 1;
    c.staged = c.guest = c.mended = true;
    cars_[size_t(me)] = c;
    place_car(cars_[size_t(me)]);
    publish(cars_[size_t(me)], me);
    ++stats_.born;
    return me;
}
void Traffic::linger(int slot, float seconds) {
    if (slot >= 0 && slot < int(cars_.size()) && troubled(slot)) cars_[size_t(slot)].dwell = (std::max)(cars_[size_t(slot)].dwell, seconds);
}
void Traffic::crank(int slot, bool starts) {
    if (slot < 0 || slot >= int(cars_.size()) || !cars_[size_t(slot)].staged) return;
    say(Cranks, slot, starts ? 1.f : 0.f);
    if (starts) cars_[size_t(slot)].trouble = 0;
}
bool Traffic::restart(int slot) {
    if (slot < 0 || slot >= int(cars_.size()) || !cars_[size_t(slot)].staged || cars_[size_t(slot)].doing != Serving) return false;
    Car& c = cars_[size_t(slot)];
    c.trouble = c.dwell = 0;
    c.staged = c.guest = false;
    c.hoot = 16;
    return true;
}
void Traffic::unstage(int slot) { if (slot >= 0 && slot < int(cars_.size()) && cars_[size_t(slot)].staged) remove(slot); }
void Traffic::signs(std::vector<Sign>& to) const {
    to.clear();
    for (size_t i = 0; i < cars_.size(); ++i) {
        const Car& c = cars_[i];
        if (c.doing != Serving || c.trouble <= 0) continue;
        uint32_t h = 0;
        const Lane& l = net_->lanes[c.lane];
        const float s = (std::max)(c.s - tail_of(c.kind) - 27 * M, 1.f);
        const Spot q = net_->at(c.lane, s, h);
        const float o = (std::min)(l.kerb - .24f * kBlock, .85f * kBlock), x = q.x - cosf(q.yaw) * o, z = q.z + sinf(q.yaw) * o;
        to.push_back({x, net_->road(x, z), z, q.yaw, int16_t(i)});
    }
}

// ------------------------------------------------------------------------------------------------ she wants to cross
void Traffic::her_way(const Scene& w) {
    Net& n = *net_;
    for (const Hers& h : hers_) {
        n.cross[h.crossing].on &= ~h.bits;
        if (h.wait && n.cross[h.crossing].waiting == 1) n.cross[h.crossing].waiting = 0;
    }
    hers_.clear();
    if (!w.count || !w.things || !w.things[0].person) { asks_ = 0; return; }
    const Obstacle& p = w.things[0];
    bool any = false;
    for (uint32_t i = 0; i < n.crossings.n; ++i) {
        const Crossing& x = n.crossings[i];
        const float dx = p.x - x.x, dz = p.z - x.z;
        if (fabsf(dx) > 7 * kBlock || fabsf(dz) > 7 * kBlock) continue;
        const float along = dx * x.dx + dz * x.dz, left = -dx * x.dz + dz * x.dx;        // left of the road's direction
        if (fabsf(along) > 1.1f * M || left > x.left + 1.4f * M || left < -x.right - 1.4f * M) continue;
        const bool on = left < x.left && left > -x.right;
        if (on) {
            const float at = (x.left - left) / (x.left + x.right) * 32;
            uint32_t bits = 0;
            for (int k = int(at) - 2; k <= int(at) + 2; ++k) if (k >= 0 && k < 32) bits |= 1u << k;
            hers_.push_back({i, bits & ~n.cross[i].on, false});
            n.cross[i].on |= bits;
            continue;
        }
        // At the kerb, and looking over it.
        const float face = -sinf(p.yaw) * x.dz + cosf(p.yaw) * x.dx;
        if (left > 0 ? face > -.35f : face < .35f) continue;
        any = true;
        asks_ += kStep;
        if (x.kind == ZebraX) { if (asks_ > .35f && !n.cross[i].waiting) { n.cross[i].waiting = 1; hers_.push_back({i, 0, true}); } }
        else if (x.kind == LightsX && x.joint >= 0 && n.joints[x.joint].pad == prom::crossing) {
            if (asks_ > .35f && n.lamps[x.joint].part != Walking) n.lamps[x.joint].people = true;
        } else n.cross[i].asks = (std::max)(n.cross[i].asks, asks_ * 2.2f);                 // a lady: they do not let her stand there for long
    }
    if (!any) asks_ = 0;
}

// ------------------------------------------------------------------------------------------------ the number 9
// Where that bus is by the book: the leg, how much of it is behind him; at one of its ends, minutes until it leaves.
Traffic::Book Traffic::book(const Service& s, float minute) const {
    const Net& n = *net_;
    const Times* out = nullptr;
    const Times* back = nullptr;
    for (const Times& t : n.times) if (int(t.route) == s.route) (t.leg ? back : out) = &t;
    Book b;
    if (!out || !back) return b;
    const float every = out->every, round = every * out->buses;
    // Trips are dealt out in turn: this bus has every `buses`-th.
    int k = s.turn;
    if (minute < out->first - 20) minute += 1440;           // the last ones after midnight
    while (k + out->buses < out->count && out->first + every * (k + out->buses) <= minute) k += out->buses;
    const float gone = minute - (out->first + every * k), home = back->first - out->first;
    if (k >= out->count) return b;
    b.there = true;
    b.trip = k;
    if (gone < -18) { b.there = false; return b; }
    if (gone < 0) { b.leg = 1; b.share = 1; b.leaves = -gone; return b; }
    if (gone < out->runs) { b.leg = 0; b.share = gone / out->runs; return b; }
    if (gone < home) { b.leg = 0; b.share = 1; b.leaves = home - gone; return b; }
    if (gone < home + back->runs) { b.leg = 1; b.share = (gone - home) / back->runs; return b; }
    b.leg = 1;
    b.share = 1;
    b.leaves = round - gone;
    if (k + out->buses >= out->count || b.leaves < 0) b.there = false;
    return b;
}
int Traffic::terminus(int route, int leg) const {
    const Route& r = net_->routes[uint32_t(route)];
    return r.nstops[leg] ? net_->chains[r.stops[leg] + r.nstops[leg] - 1u] : -1;
}
// At the end of its way it begins the way back, on the same piece of road.
void Traffic::turn_back(Car& c, int me) {
    const Route& r = net_->routes[uint32_t(c.route)];
    if (c.lane != net_->chains[r.lanes[c.leg] + r.nlanes[c.leg] - 1u] || !closed(c.route, c.leg)) return;
    const int last = terminus(c.route, c.leg);
    if (last >= 0 && net_->stops[uint32_t(last)].lane == c.lane && c.next_stop != last + 1 && c.s < net_->stops[uint32_t(last)].s + 3 * M) return;
    c.leg ^= 1;
    c.chain = 0;
    c.npath = 0;
    c.rang = false;
    c.stop = -1;
    for (Service& s : service_) if (s.car == me) { s.leg = c.leg; s.at = c.s; }
}
// A leg in the bus's own measure: a metre in the town takes it twice as long as one out on the A37. Up to a stop, or, with
// stop -1, the other way round: which plain distance `share` of it is.
float Traffic::share_of(int route, int leg, int stop, float share) const {
    const Net& n = *net_;
    const Route& r = n.routes[uint32_t(route)];
    const uint16_t* q = n.chains.at + r.lanes[leg];
    const Stop &from = n.stops[uint32_t(first_stop(route, leg))], &to = n.stops[uint32_t(terminus(route, leg))];
    float all = 0, here = -1;
    for (int pass = 0; pass < 2; ++pass) {
        const float want = share * all;
        float sum = 0, plain = 0;
        for (int k = 0; k < r.nlanes[leg]; ++k) {
            const Lane& l = n.lanes[q[k]];
            const float heavy = l.flags & Country ? 1.f : 2.f, a = k ? 0.f : from.s, b = q[k] == to.lane && k + 1 == r.nlanes[leg] ? to.s : l.length;
            if (!pass && stop >= 0 && n.stops[uint32_t(stop)].lane == q[k]) here = sum + (n.stops[uint32_t(stop)].s - a) * heavy;
            if (k + 1 < r.nlanes[leg] && (q[k + 1] == l.left || q[k + 1] == l.right)) continue;
            if (pass && sum + (b - a) * heavy >= want) return plain + a + (want - sum) / heavy;
            sum += (b - a) * heavy;
            plain += b;
        }
        if (!pass) all = (std::max)(sum, 1.f);
        if (pass) return plain;
        if (stop >= 0) return clampf(here / all, 0.f, 1.f);
    }
    return 0;
}
int Traffic::first_stop(int route, int leg) const {         // the last one of the way that led here
    const Route& r = net_->routes[uint32_t(route)];
    return net_->chains[r.stops[leg ^ 1] + r.nstops[leg ^ 1] - 1u];
}
bool Traffic::closed(int route, int leg) const {            // does the way back begin where this one ends?
    const Route& r = net_->routes[uint32_t(route)];
    return net_->chains[r.lanes[leg] + r.nlanes[leg] - 1u] == net_->chains[r.lanes[leg ^ 1]];
}
// Minutes past midnight at which it is due at a stop, trip by trip. -1: no more.
float Traffic::due(int route, int leg, int stop, int trip) const {
    for (const Times& t : net_->times)
        if (int(t.route) == route && int(t.leg) == leg)
            return trip < 0 || trip >= t.count ? -1.f : t.first + t.every * trip + t.runs * share_of(route, leg, stop);
    return -1;
}
void Traffic::ring(int slot) {
    if (slot < 0 || slot >= int(cars_.size()) || cars_[slot].route < 0 || cars_[slot].rang) return;
    cars_[slot].rang = true;
    say(Bell, slot, 1);
}
void Traffic::aboard(int slot, bool on) { if (slot >= 0 && slot < int(cars_.size())) cars_[slot].guest = on; }
Bus Traffic::bus(int slot) const {
    Bus b;
    if (slot < 0 || slot >= int(cars_.size()) || cars_[slot].doing == Nothing || cars_[slot].route < 0) return b;
    const Car& c = cars_[slot];
    const Net& n = *net_;
    const Route& r = n.routes[uint32_t(c.route)];
    b.there = true;
    b.route = c.route;
    b.leg = c.leg;
    b.number = r.number;
    b.rang = c.rang;
    b.stands = c.doing == Serving && c.stop >= 0;
    b.stop = c.doing == Serving ? c.stop : -1;
    // The next one on his way.
    bool seen = false;
    for (int k = c.chain; k < r.nlanes[c.leg] && b.next < 0; ++k) {
        const uint16_t lane = n.chains[r.lanes[c.leg] + uint32_t(k)];
        seen |= lane == c.lane;
        if (!seen) continue;
        for (int j = 0; j < r.nstops[c.leg]; ++j) {
            const int s = n.chains[r.stops[c.leg] + uint32_t(j)];
            if (n.stops[uint32_t(s)].lane == lane && (lane != c.lane || n.stops[uint32_t(s)].s > c.s + 1.5f * M) && s != b.stop) { b.next = s; b.last = j + 1 == r.nstops[c.leg]; break; }
        }
    }
    if (b.next < 0 && closed(c.route, c.leg)) b.end = true;
    b.dwell = c.dwell;
    return b;
}

// ------------------------------------------------------------------------------------------------ struck
void Traffic::strike(int slot, float vx, float vz, float spin) {
    if (slot < 0 || slot >= int(cars_.size())) return;
    Car& c = cars_[size_t(slot)];
    if (c.doing == Nothing || c.route >= 0 && hypotf(vx, vz) < 2 * M) return;
    if (c.doing == Arriving || c.doing == Departing) return;
    c.doing = Serving;
    c.knocked = 1;
    c.kx = vx;
    c.kz = vz;
    c.kspin = clampf(spin, -4.f, 4.f);
    c.nclaim = 0;
    c.npath = 0;
    c.holding = false;
    c.over = 0;
    c.v = 0;
    c.dwell = 1e6f;
    c.scared = 0;
}
void Traffic::slide(Car& c, int me) {
    const Net& n = *net_;
    const Shape& b = shapes[c.kind];
    float v = hypotf(c.kx, c.kz);
    if (c.knocked == 1) {
        const float hold = 6.2f * M * kStep, k = v > hold ? (v - hold) / v : 0.f;        // tyres sideways
        c.kx *= k;
        c.kz *= k;
        c.kspin = ease(c.kspin, 0, 2.6f * kStep);
        c.x += c.kx * kStep;
        c.z += c.kz * kStep;
        c.yaw += c.kspin * kStep;
        c.rx = c.x - sinf(c.yaw) * b.base * .5f;
        c.rz = c.z - cosf(c.yaw) * b.base * .5f;
        if (k <= 0 && fabsf(c.kspin) < .05f) {
            c.knocked = 2;
            c.dwell = 14 + 26 * dice_.unit();
            say(Horn, me, .8f);
        }
    } else {
        c.dwell -= kStep;
        if (c.dwell > 0) return;
        // Back into his lane from where he stands, unless he stands the wrong way round.
        const float fx = c.x + sinf(c.yaw) * b.base * .5f, fz = c.z + cosf(c.yaw) * b.base * .5f;
        float best = 1e30f, side = 0;
        int lane = -1;
        for (uint32_t i = 0; i < n.lanes.n; ++i) {
            const Lane& l = n.lanes[i];
            if (l.kind != Road || l.length < 30 * M) continue;
            float o = 0;
            const float s = n.nearest(i, fx, fz, o);
            uint32_t h = 0;
            const Spot q = n.at(i, s, h);
            const float d = hypotf(q.x - fx, q.z - fz) + 1.5f * kBlock * fabsf(turn_to(q.yaw, c.yaw));
            if (fabsf(turn_to(q.yaw, c.yaw)) > 1.4f || s < 2 * M || l.length - s < 14 * M || d >= best) continue;
            best = d;
            lane = int(i);
            side = o;
            c.s = s;
        }
        if (lane < 0 || best > 7 * kBlock) { c.dwell = 20; c.still = 300; return; }      // somebody will come for it; nobody has to see that
        const Obstacle none{};
        (void)none;
        for (uint32_t k = 0; k < on_count_[uint32_t(lane)]; ++k) {                      // not into those who drive by
            const On& o = on_[on_first_[uint32_t(lane)] + k];
            if (fabsf(o.s - c.s) < 14 * M || o.s < c.s && c.s - o.s < cars_[o.car].v * 3) { c.dwell = .5f; return; }
        }
        c.lane = uint16_t(lane);
        c.hint = 0;
        c.side = side;
        c.slide = 0;
        c.from = -1;
        c.knocked = 0;
        c.doing = Driving;
        c.still = 0;
        if (c.goal < 0 || cost_[size_t(c.goal) * n.lanes.n + c.lane] == 0xFFFF) { c.out = 0; give_goal(c); }
        plan(c, me);
        place_car(c);
    }
}
