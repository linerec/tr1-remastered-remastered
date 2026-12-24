// What people keep clear of, and how they get away from it. Part of city_walkers.cpp.
//
// The mind says what (shun: a body in the street, she with her pistols) and how far off this one wants to be (Move::off). He
// turns and goes: along the ways, so that no wall and no stall is in it, at every corner on by the one that leads away and is not
// already full, and there he turns round. Whoever comes later finds no way through the middle: his route costs him there, and
// where nothing is left he stops short of it and lets the mind say what he does.
constexpr float kPassing = 1.6f * kBlock;                   // how far from its line a way is walked
constexpr float kShy = 5 * M;
bool out_of_doors(uint8_t kind) { return kind == Stall || kind == Bench || kind == Monument || kind == Quay || kind == Grass || kind == Brink || kind == News; }

void Walkers::shunning() {
    int n = 0;
    const minds::Shun* const at = will_.shun ? will_.shun(n) : nullptr;
    nshun_ = (std::min)(n, kShun);
    uint32_t key = 0;
    for (int i = 0; i < nshun_; ++i) {
        shun_[i] = at[i];
        if (!at[i].moves) key = mix(key ^ uint32_t(int(at[i].x)) * 0x9e3779b1u ^ uint32_t(int(at[i].z)) * 0x85ebca6bu ^ uint32_t(int(at[i].r * .02f)));
    }
    if (key == barred_key_) return;
    barred_key_ = key;
    std::fill(barred_.begin(), barred_.end(), uint8_t(0));
    const Net& net = *net_;
    for (int i = 0; i < nshun_; ++i) {
        const minds::Shun& c = shun_[i];
        if (c.moves) continue;
        for (uint32_t w = 0; w < net.ways.n; ++w) {
            const Way& e = net.ways[w];
            const Node& a = net.nodes[e.a];
            if (e.kind == Doorway || hypotf(a.x - c.x, a.z - c.z) > e.length + c.r + kShy + 2 * kPassing) continue;
            for (float s = 0; s <= e.length && !(barred_[w] & 1); s += 1.5f * M) { const float d = widest(w, s, c); barred_[w] |= uint8_t(d < c.r ? 3 : d < c.r + kShy ? 2 : 0); }
        }
    }
}
float Walkers::to_go(int slot) const {
    if (slot < 0 || slot >= int(men_.size())) return 0;
    const Man& m = men_[size_t(slot)];
    if (!m.nleg || m.leg >= m.nleg) return 0;
    float all = m.back ? m.s : net_->ways[m.way].length - m.s;
    for (int i = m.leg; i < m.nleg; ++i) all += net_->ways[m.route[i] & 0x7FFF].length;
    return all / M;
}
bool Walkers::way_at(float x, float z, float reach, uint16_t& way, float& s) const {         // the nearest one, on the pavement
    const Net& n = *net_;
    float least = reach;
    bool found = false;
    for (uint32_t w = 0; w < n.ways.n; ++w) {
        const Way& e = n.ways[w];
        if (e.kind == Doorway || e.kind == Over || hypotf(n.nodes[e.a].x - x, n.nodes[e.a].z - z) > e.length + least) continue;
        float l, r;
        for (float at = 0; at <= e.length; at += .9f * M) { const Spot q = n.walk(w, at, 0, l, r); const float d = hypotf(q.x - x, q.z - z); if (d < least) { least = d; way = uint16_t(w); s = at; found = true; } }
    }
    return found;
}
bool Walkers::kerb_for(float x, float z, float& kx, float& kz) {
    const Net& n = *net_;
    uint16_t way = 0;
    float s = 0;
    if (!way_at(x, z, 24 * M, way, s)) return false;
    ++mark_;
    heap_.clear();
    const auto more = [](const auto& a, const auto& b) { return a.first > b.first; };
    const auto push = [&](uint32_t k, float cost) {
        if (path_mark_[k] == mark_ && path_cost_[k] <= cost) return;
        path_mark_[k] = mark_;
        path_cost_[k] = cost;
        heap_.push_back({cost, uint16_t(k)});
        std::push_heap(heap_.begin(), heap_.end(), more);
    };
    push(n.ways[way].a, s);
    push(n.ways[way].b, n.ways[way].length - s);
    while (!heap_.empty()) {
        std::pop_heap(heap_.begin(), heap_.end(), more);
        const auto t = heap_.back();
        heap_.pop_back();
        const Node& q = n.nodes[t.second];
        if (t.first > path_cost_[t.second] + 1) continue;
        if (t.first > 260 * M) return false;
        // A carriageway beside it, wide enough to be one, and a lane of it.
        for (int k = 0; k < 8; ++k) {
            const float a = k * .7854f, sn = sinf(a), cs = cosf(a);
            const int l = n.lies(q.x + sn * 3.4f * M, q.z + cs * 3.4f * M), o = n.lies(q.x + sn * 5.6f * M, q.z + cs * 5.6f * M);
            if (l < 0 || !(l & 8) || o < 0 || !(o & 8)) continue;
            const float u = q.x + sn * 4.4f * M, v = q.z + cs * 4.4f * M;
            for (uint32_t i = 0; i < n.lanes.n; ++i) {
                const Lane& e = n.lanes[i];
                if (e.kind != Road || hypotf(n.points[e.first].x - u, n.points[e.first].z - v) > e.length + 5 * M) continue;
                float side = 0;
                const float at = n.nearest(i, u, v, side);
                uint32_t hint = 0;
                const Spot p = n.at(i, at, hint);
                if (hypotf(p.x - u, p.z - v) < 3 * M) { kx = u; kz = v; return true; }
            }
        }
        for (int i = 0; i < q.count; ++i) {
            const uint16_t w = n.node_ways[q.first + i];
            const Way& e = n.ways[w];
            if (e.kind != Doorway) push(e.a == t.second ? e.b : e.a, t.first + e.length * (e.kind == Over ? 1.6f : 1.f));
        }
    }
    return false;
}
// The furthest from it that anybody can pass at that point of a way.
float Walkers::widest(uint32_t way, float s, const minds::Shun& c) const {
    float l, r;
    const Spot q = net_->walk(way, s, 0, l, r);
    const float on = hypotf(q.x - c.x, q.z - c.z);
    if (on > c.r + kShy + kPassing) return on;
    const float a = (std::min)(l, kPassing) * .9f, b = -(std::min)(r, kPassing) * .9f, nx = -cosf(q.yaw), nz = sinf(q.yaw);     // to the left of it
    return (std::max)(on, (std::max)(hypotf(q.x + nx * a - c.x, q.z + nz * a - c.z), hypotf(q.x + nx * b - c.x, q.z + nz * b - c.z)));
}
float Walkers::clear_of(float x, float z) const {           // how far from the nearest of them
    float d = kNowhere;
    for (int i = 0; i < nshun_; ++i) d = (std::min)(d, hypotf(shun_[i].x - x, shun_[i].z - z));
    return d;
}
bool Walkers::shut(int place, float shy) const {           // no door near it, and nobody buys oranges beside it
    const Place& p = net_->places[place];
    for (int i = 0; i < nshun_; ++i) if (!shun_[i].moves && hypotf(shun_[i].x - p.x, shun_[i].z - p.z) < (doorway(p.kind) ? shun_[i].r + shy + .5f * M : (std::max)(shun_[i].r + shy, 2.2f * shun_[i].r))) return true;
    return false;
}
// Do his next steps lead him into it? Those that lead out of it do not count.
bool Walkers::into(const Man& m, float look) const {
    const Net& n = *net_;
    for (int i = 0; i < nshun_; ++i) {
        const minds::Shun& c = shun_[i];
        const float now = hypotf(m.x - c.x, m.z - c.z);
        const float r = c.r + m.shy;
        if (c.moves || now > r + look) continue;
        uint32_t way = m.way;
        bool back = m.back;
        float s = m.s;
        int leg = m.leg;
        for (float go = 0; go < look; go += 1.2f * M) {
            const bool ending = leg >= m.nleg && m.place >= 0 && way == n.places[m.place].way;
            const float to = ending ? n.places[m.place].s : 0.f;
            if (ending && fabsf(s - to) < 1.2f * M) { if (shut(m.place, m.shy) && !m.trip) return true; break; }
            s += back ? -1.2f * M : 1.2f * M;
            if (s < 0 || s > n.ways[way].length) {
                if (leg >= m.nleg) break;
                const uint16_t q = m.route[leg++];
                way = q & 0x7FFF;
                back = (q & 0x8000) != 0;
                s = back ? n.ways[way].length : 0.f;
            }
            const float d = widest(way, s, c);
            if (d < r && d < now - .4f * M) return true;
        }
    }
    return false;
}
// Where he wanted to go is where it lies: the next one of the kind, or none.
int Walkers::instead_of(int place, float shy) const {
    const Net& n = *net_;
    const Place& p = n.places[place];
    int best = -1;
    float least = 90 * M;
    for (uint16_t k : by_kind_[p.kind]) {
        const Place& q = n.places[k];
        const float d = hypotf(q.x - p.x, q.z - p.z);
        if (d < least && k != place && !shut(k, shy) && !barred_[q.way] && (lined(q.kind) ? line_[k].size() < q.room : taken_[k] < q.room)) { least = d; best = k; }
    }
    return best;
}
// Nobody goes on with his shopping there. The next thing in his day that is somewhere else, or home.
bool Walkers::elsewhere(Man& m, int me) {
    Entry e[kDay];
    const int count = diary(m.id, plan_ == 6 ? 0 : plan_ + 1, e, kDay);
    if (!count) return false;
    int to = e[0].place;
    uint8_t why = ToHome;
    for (int k = m.line + 1; k < count && k <= m.line + 2; ++k) if (e[k].place != uint16_t(m.aim) && !shut(e[k].place, m.shy + 6 * M) && !out_of_doors(net_->places[e[k].place].kind)) { to = e[k].place; why = e[k].purpose; break; }
    if (shut(to, m.shy)) return false;
    m.purpose = why;
    m.there = Away;
    set_out(m, me, to);
    return true;
}
// He stands up, lets go of the counter, breaks off: from now on he is somebody on foot, and by himself.
void Walkers::rouse(Man& m, int me) {
    if (m.with >= 0) {
        const Man& a = men_[m.with];
        m.place = a.place; m.aim = a.aim; m.there = a.there; m.purpose = a.purpose; m.line = a.line;
        m.with = -1;
    }
    leave_place(m, me);
    m.nleg = m.leg = 0;
    m.last = m.crossing = false;
    m.wait = m.stuck = m.until = 0;
    m.aside = true;
    if (m.doing != Walk && m.doing != Hurry) { m.doing = Walk; m.vx = m.vz = 0; m.phase = 0; }
}
void Walkers::turn_from(Man& m, float x, float z) const {
    const Net& n = *net_;
    const float length = n.ways[m.way].length, a = clampf(m.s - 3 * M, 0, length), b = clampf(m.s + 3 * M, 0, length);
    float l, r;
    const Spot p = n.walk(m.way, a, 0, l, r), q = n.walk(m.way, b, 0, l, r);
    const float pa = hypotf(p.x - x, p.z - z), pb = hypotf(q.x - x, q.z - z);
    m.back = pa > pb;
}
void Walkers::go_off(Man& m) {                              // from fx fz, offr of it
    m.off = 1;
    m.slips = m.own_ = false;
    m.nleg = m.leg = 0;
    m.last = m.crossing = false;
    m.stuck = m.wait = 0;
    if (hypotf(m.x - m.fx, m.z - m.fz) > 9 * M || !escape(m, (std::min)(.9f * m.offr, 13 * M))) turn_from(m, m.fx, m.fz);
}
// On from the end of this way: by the one that leads away from it, or up to it. False: there is none.
bool Walkers::off_next(Man& m) {
    const Net& n = *net_;
    const uint16_t node = m.back ? n.ways[m.way].a : n.ways[m.way].b;
    const Node& k = n.nodes[node];
    const float here = hypotf(k.x - m.fx, k.z - m.fz), others = m.off > 0 ? clear_of(k.x, k.z) : 0.f;
    float best = .3f * M;
    int pick_ = -1;
    for (int i = 0; i < k.count; ++i) {
        const uint16_t t = n.node_ways[k.first + i];
        const Way& e = n.ways[t];
        if (t == m.way || e.kind == Doorway) continue;
        float l, r;
        const bool against = e.b == node;
        const float in = (std::min)(6 * M, e.length);
        const Spot q = n.walk(t, against ? e.length - in : in, 0, l, r);
        const float there = hypotf(q.x - m.fx, q.z - m.fz);
        float gain = m.off > 0 ? there - here + .5f * (std::min)(0.f, clear_of(q.x, q.z) - others) : here - there;
        if (gain < .3f * M) continue;
        if (e.kind == Over) gain -= 3.6f * M;               // over the road only if nothing else is left
        if (m.off > 0) {
            if (n.nodes[against ? e.a : e.b].count < 2 && there < m.offr) gain -= 3 * M;        // a corner to be caught in
            gain -= 2.5f * M * (std::min)(crowd_[t], 1.4f);
            if (l + r < 1.6f * M) gain -= .8f * M;
            gain += 2.2f * M * (chance(m.id ^ t, 61) - .5f);          // not all by the same
        }
        if (gain > best) { best = gain; pick_ = t; }
    }
    if (pick_ < 0) return m.off > 0 && here < (std::min)(.75f * m.offr, 10 * M) && escape(m, (std::min)(.9f * m.offr, 13 * M));
    m.route[0] = uint16_t(uint32_t(pick_) | (n.ways[pick_].b == node ? 0x8000u : 0u));
    m.nleg = 1;
    m.leg = 0;
    m.slips = false;
    return true;
}
// He is close to it: the shortest way out, wide of it where there is room and not all by the same, even if it leads nearer at first.
bool Walkers::escape(Man& m, float far_) {
    const Net& n = *net_;
    const Way& a = n.ways[m.way];
    ++mark_;
    heap_.clear();
    const auto more = [](const auto& x, const auto& y) { return x.first > y.first; };
    const auto push = [&](uint32_t k, float cost, int32_t from) {
        if (path_mark_[k] == mark_ && path_cost_[k] <= cost) return;
        path_mark_[k] = mark_;
        path_cost_[k] = cost;
        path_from_[k] = from;
        heap_.push_back({cost, uint16_t(k)});
        std::push_heap(heap_.begin(), heap_.end(), more);
    };
    push(a.a, m.s, -1);
    push(a.b, a.length - m.s, -1);
    int end = -1;
    while (!heap_.empty()) {
        std::pop_heap(heap_.begin(), heap_.end(), more);
        const auto t = heap_.back();
        heap_.pop_back();
        const uint32_t k = t.second;
        if (t.first > path_cost_[k] + 1) continue;
        if (t.first > 160 * M) break;
        const Node& q = n.nodes[k];
        if (path_from_[k] >= 0 && hypotf(q.x - m.fx, q.z - m.fz) > far_) { end = int(k); break; }
        for (int i = 0; i < q.count; ++i) {
            const uint16_t w = n.node_ways[q.first + i];
            const Way& e = n.ways[w];
            if (e.kind == Doorway) continue;
            float l, r;
            const Spot mid = n.walk(w, .5f * e.length, 0, l, r);
            const float d = hypotf(mid.x - m.fx, mid.z - m.fz);
            push(e.a == k ? e.b : e.a, t.first + e.length * (1 + 5 * clampf(1 - d / (7 * M), 0.f, 1.f) + .6f * chance(m.id ^ w, 61) + .8f * (std::min)(crowd_[w], 1.4f)) + (e.kind == Over ? 12 * M : 0.f), int32_t(w));
        }
    }
    if (end < 0) return false;
    uint16_t way[64];
    int len = 0;
    uint32_t k = uint32_t(end);
    while (path_from_[k] >= 0 && len < 63) {
        const uint16_t w = uint16_t(path_from_[k]);
        const bool against = n.ways[w].a == k;
        way[len++] = uint16_t(w | (against ? 0x8000 : 0));
        k = against ? n.ways[w].b : n.ways[w].a;
    }
    if (path_from_[k] >= 0) return false;
    m.back = k == a.a && !(a.a == a.b && m.s > a.length * .5f);
    m.slips = false;
    const float now = hypotf(m.x - m.fx, m.z - m.fz);
    for (int i = 0; i < len; ++i) {
        const uint16_t w = m.route[i] = way[len - 1 - i];
        const Node& q = n.nodes[w & 0x8000 ? n.ways[w & 0x7FFF].b : n.ways[w & 0x7FFF].a];
        m.slips = m.slips || hypotf(q.x - m.fx, q.z - m.fz) < now - .6f * M;
    }
    m.nleg = uint8_t(len);
    m.leg = 0;
    return true;
}
// Up to it: to that point of the ways beside it which he comes to soonest. False: it is there and he is here, and no way of any
// decent length between them.
bool Walkers::up_to(Man& m) {
    const Net& n = *net_;
    constexpr int kTry = 6;                                 // the nearest by the crow may be on the other side of a road
    struct { float d, s; int way; } best[kTry];
    for (auto& b : best) b = {kNowhere, 0, -1};
    const float reach = m.near_ ? 14 * M : 9 * M;
    for (uint32_t w = 0; w < n.ways.n; ++w) {
        const Way& e = n.ways[w];
        if (e.kind == Doorway || e.kind == Over || hypotf(n.nodes[e.a].x - m.fx, n.nodes[e.a].z - m.fz) > e.length + reach) continue;
        float least = reach, at = -1, l, r;
        for (float s = 0; s <= e.length; s += 1.1f * M) { const Spot q = n.walk(w, s, 0, l, r); const float d = hypotf(q.x - m.fx, q.z - m.fz); if (d < least) { least = d; at = s; } }
        if (at < 0) continue;
        int k = kTry;
        for (; k > 0 && best[k - 1].d > least; --k) if (k < kTry) best[k] = best[k - 1];
        if (k < kTry) best[k] = {least, at, int(w)};
    }
    const float far_ = hypotf(m.x - m.fx, m.z - m.fz);
    float least = m.brisk > 0 ? 5 * far_ + 90 * M : 2.2f * far_ + 14 * M;          // whoever is on duty goes however long it is
    Man take = m;
    bool found = false;
    for (const auto& b : best) {
        if (b.way < 0) continue;
        Man t = m;
        float l, r;
        const Spot q = n.walk(uint32_t(b.way), b.s, 0, l, r);
        if (!route(t, uint32_t(b.way), b.s, q.x, q.z)) continue;
        float all = 1.5f * b.d;
        if (!t.nleg) all += fabsf(b.s - t.s);
        else {
            all += t.back ? t.s : n.ways[t.way].length - t.s;
            for (int i = 0; i + 1 < t.nleg; ++i) all += n.ways[t.route[i] & 0x7FFF].length;
            all += t.route[t.nleg - 1] & 0x8000 ? n.ways[b.way].length - b.s : b.s;
        }
        if (all < least) { least = all; take = t; found = true; }
    }
    if (found) m = take;
    m.last = false;
    return found;
}
// Is he where he wanted to be? Not on the road, and not on somebody's toes.
bool Walkers::off_done(Man& m, int me) {
    const Net& n = *net_;
    const float d = hypotf(m.x - m.fx, m.z - m.fz);
    if (n.ways[m.way].kind == Over || m.over >= 0 || m.crossing) return false;
    if (m.off < 0) return d <= m.offr;
    if ((std::min)(d, clear_of(m.x, m.z) + 2.5f * M) < m.offr) return false;
    if (d > m.offr + 7 * M) return true;
    const int cx = int(m.x / kCell), cz = int(m.z / kCell);
    for (int i = (std::max)(cx - 1, 0); i <= (std::min)(cx + 1, kCells - 1); ++i)
        for (int j = (std::max)(cz - 1, 0); j <= (std::min)(cz + 1, kCells - 1); ++j)
            for (int32_t k = cell_[size_t(i) * kCells + j]; k >= 0; k = next_[k])
                if (k != me && men_[k].with != me && men_[k].doing != Walk && men_[k].doing != Hurry && hypotf(men_[k].x - m.x, men_[k].z - m.z) < .85f * M) return false;
    return true;
}
void Walkers::off_stop(Man& m) {
    m.off = m.haste = 0;
    m.slips = m.own_ = false;
    m.nleg = m.leg = 0;
    m.last = false;
    m.arrived = m.halt = true;
    m.doing = Stand;
    m.vx = m.vz = 0;
    m.ask = 0;
}
// The mind sends him off, or up to it. Asked again on the way he is not turned round.
void Walkers::set_off(Man& m, int me, const minds::Move& v, bool walks) {
    float x = m.x, z = m.z;
    if (!will_.where(v.at & ~minds::kOffAt, x, z)) return;
    if (!walks || m.with >= 0) rouse(m, me);
    const int way = v.off < 0 ? -1 : 1;
    bool on = m.off == way && !m.halt;
    if (on && way < 0 && hypotf(x - m.gx, z - m.gz) > 2.5f * M) on = false;      // whom he is after has gone on
    m.gx = x; m.gz = z;
    m.brisk = v.pace * M;
    m.halt = m.trip = m.goal = m.hid = false;
    m.aside = true;
    m.act = minds::kActNone;
    m.fx = x; m.fz = z;
    m.offr = fabsf(v.off) * M;
    m.haste = v.haste;
    m.near_ = v.into;
    if (m.doing == Stand) m.doing = Walk;
    if (on) return;
    if (m.near_) {                                          // he has come straight across the square: which way is he on now?
        uint16_t w = m.way;
        float s = m.s;
        if (way_at(m.x, m.z, 7 * M, w, s) && w != m.way) { m.way = w; m.s = s; }
        else if (w == m.way) m.s = s;
    }
    go_off(m);
    m.off = int8_t(way);
    if (way < 0 && !up_to(m)) off_stop(m);
}
// One who knows nothing of it, or has seen enough: does his way lead through the middle? Then round it, to the next stall of the
// kind, or he stops short and turns.
void Walkers::keep_clear(Man& m, int me) {
    if (!into(m, 13 * M)) return;
    if (tick_ - m.turned > 360 && m.place >= 0) {
        m.turned = tick_;
        m.turns = uint8_t((std::min)(m.turns + 1, 200));
        const bool closed = shut(m.place, m.shy), free_ = m.purpose != ToWork && m.purpose != ToHome && m.purpose != ToSchool && !m.trip;
        if (closed && free_ && (m.shy > 0 || m.turns > 1 || chance(m.id, 63) < .6f) && elsewhere(m, me) && !into(m, 13 * M)) return;
        const int other = shut(m.place, m.shy) ? instead_of(m.place, m.shy) : int(m.place);
        if (other >= 0) { const bool trip = m.trip; set_out(m, me, other); m.trip = trip; }
        if (other >= 0 && !into(m, 13 * M)) return;
    }
    float least = kNowhere;
    for (int i = 0; i < nshun_; ++i) {
        const float d = hypotf(shun_[i].x - m.x, shun_[i].z - m.z);
        if (!shun_[i].moves && d < least) { least = d; m.fx = shun_[i].x; m.fz = shun_[i].z; m.offr = shun_[i].r + m.shy + (2 + 7 * chance(m.id, 62)) * M; }
    }
    m.trip = m.goal = false;
    m.aside = true;
    if (least > m.offr) { off_stop(m); m.barred = true; return; }          // far enough: he stays where he is
    m.haste = 0;
    go_off(m);
    m.own_ = true;
}
// Many stand there: whoever has somebody at his elbow shuffles a little to the side, as far as the pavement goes.
void Walkers::make_room(Man& m, int me, float dt) {
    float px = 0, pz = 0;
    const int cx = int(m.x / kCell), cz = int(m.z / kCell);
    for (int i = (std::max)(cx - 1, 0); i <= (std::min)(cx + 1, kCells - 1); ++i)
        for (int j = (std::max)(cz - 1, 0); j <= (std::min)(cz + 1, kCells - 1); ++j)
            for (int32_t k = cell_[size_t(i) * kCells + j]; k >= 0; k = next_[k]) {
                const Man& o = men_[k];
                if (k == me || o.with == me || o.doing == Walk || o.doing == Hurry || o.doing == Run) continue;
                float dx = m.x - o.x, dz = m.z - o.z, d = hypotf(dx, dz);
                if (d > .72f * M) continue;
                if (d < 1) { dx = me < k ? 1.f : -1.f; dz = .3f; d = 1; }
                px += dx / d * (.72f * M - d); pz += dz / d * (.72f * M - d);
            }
    const float l = hypotf(px, pz);
    if (l < .04f * M) return;
    const float go = (std::min)(l, .32f * M * dt), x = m.x + px / l * go, z = m.z + pz / l * go;
    float left, right;
    const Spot q = net_->walk(m.way, m.s, 0, left, right);
    const float side = (x - q.x) * -cosf(q.yaw) + (z - q.z) * sinf(q.yaw), was = (m.x - q.x) * -cosf(q.yaw) + (m.z - q.z) * sinf(q.yaw);
    if ((side > left && side > was) || (side < -right && side < was)) return;
    m.x = x; m.z = z;
}
