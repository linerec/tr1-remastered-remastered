// Included once in city_walkers.cpp: Lara among them (city_crowd.h). Nobody makes way for somebody he has not seen; who
// has seen her turns a shoulder, gives a hand's breadth of his path or steps half a pace aside; the rest is touch.
crowd::Manners Walkers::manners(uint32_t id, uint8_t extra) {
    crowd::Manners h;
    const float kind = chance(id, 60);
    const bool old = (extra & Old_) != 0, child = (extra & Child) != 0;
    h.delay = (.22f + .45f * chance(id, 61)) * (old ? 1.5f : 1.f);
    h.most = kind < .12f ? .06f : (.20f + .20f * chance(id, 62)) * (old ? .7f : 1.f);
    h.early = (kind < .12f ? .9f : 1.2f + .6f * chance(id, 63)) * (child ? .8f : 1.f);
    h.share = kind < .12f ? .15f : kind > .6f ? .75f : .5f;
    return h;
}
namespace {
// Taken up with something else: he sees her late, or not before she is there.
float heeds(uint8_t doing, uint8_t act) {
    if (doing == Call) return .15f;
    switch (act) {
    case city::ActPhone: case city::ActRead: case city::ActSitRead: case city::ActPapers: case city::ActNote: case city::ActPhoto: return .15f;
    case city::ActTalk: case city::ActListen: case city::ActBrowse: case city::ActEat: case city::ActCounter: case city::ActReach: return .35f;
    default: break;
    }
    if (act >= city::ActTalkAngry && act <= city::ActHearSure) return .35f;
    return doing == Talk || doing == Browse ? .35f : 1.f;
}
bool on_his_feet(uint8_t doing) { return doing != Away && doing != Sit && doing != Lie && doing != Board && doing != Cower; }
}
crowd::Body Walkers::body(int i) const {
    const Man& m = men_[size_t(i)];
    crowd::Body b;
    b.x = m.x; b.z = m.z; b.y = out_[size_t(i)].now.y;
    b.yaw = m.yaw - m.by.turned;
    b.vx = m.vx; b.vz = m.vz;
    b.who = i;
    if (m.extra & Child) crowd::as_child(b, 1.05f + .45f * chance(m.id, 64)); else b.tall = 1.62f + .2f * chance(m.id, 64);
    if (m.extra & Old_) b.trait |= crowd::Aged;
    if (m.doing == Sit || m.doing == Lie || m.doing == Board) b.trait |= crowd::Sits;
    if (m.doing == Lean || m.doing == WaitKerb || m.doing == Browse) b.trait |= crowd::Tight;
    if (m.as == city::ActPram || m.as == city::ActDog || m.as == city::ActTrolley) b.trait |= crowd::Wide;
    const auto bears = [](const Man& k) { return k.as >= city::ActBearFore && k.as <= city::ActHoldAft || k.act >= city::ActBearFore && k.act <= city::ActHoldAft; };
    if (bears(m) || (m.with >= 0 && bears(men_[size_t(m.with)])) || (will_.firm && will_.firm(m.id))) b.trait |= crowd::Firm;
    if (m.by.aware >= 1) b.trait |= crowd::Knows;
    if (chance(m.id, 60) < .12f) b.trait |= crowd::Rude;
    if (m.doing == Walk || m.doing == Hurry || m.doing == Run) b.trait |= crowd::Walks;
    return b;
}
int Walkers::bodies(float x, float z, float reach, crowd::Body* out, int room) const {
    if (!net_ || cell_.empty()) return 0;
    int n = 0;
    float far_[64];
    room = (std::min)(room, 64);
    const int lo_x = int(clampf((x - reach) / kCell, 0, kCells - 1.f)), hi_x = int(clampf((x + reach) / kCell, 0, kCells - 1.f));
    const int lo_z = int(clampf((z - reach) / kCell, 0, kCells - 1.f)), hi_z = int(clampf((z + reach) / kCell, 0, kCells - 1.f));
    for (int i = lo_x; i <= hi_x; ++i)
        for (int j = lo_z; j <= hi_z; ++j)
            for (int32_t k = cell_[size_t(i) * kCells + size_t(j)]; k >= 0; k = next_[k]) {
                const Man& m = men_[k];
                if (m.doing == Away || m.hid) continue;
                const float d = hypotf(m.x - x, m.z - z);
                if (d > reach || (n == room && d >= far_[n - 1])) continue;
                int at = n < room ? n++ : n - 1;                // the nearest ones, in order
                for (; at && far_[at - 1] > d; --at) { far_[at] = far_[at - 1]; out[at] = out[at - 1]; }
                far_[at] = d;
                out[at] = body(int(k));
            }
    return n;
}
bool Walkers::can_stand(int slot, float x, float z, const Scene& w) const {
    const int on = net_->lies(x, z);
    if (on < 0 || on & 16) return false;
    const Man& m = men_[size_t(slot)];
    // Nobody is pushed off the kerb; who is on the road already may be moved there.
    if (on & 8 && !(net_->lies(m.x, m.z) & 8)) return false;
    return !w.solid || !w.solid(m.x, m.z, x, z);
}
#include "city_passing.inl"
void Walkers::nudge(const crowd::Push& p) {
    if (p.who < 0 || p.who >= int(men_.size())) return;
    Man& m = men_[size_t(p.who)];
    if (!on_his_feet(m.doing)) { if (p.touch) m.by.touch = p.touch; return; }
    crowd::Nearby& s = m.by;
    s.px = p.dx; s.pz = p.dz;
    s.hand = p.hand;
    s.hit = p.body;
    s.rest = (std::max)(s.rest, 1.2f + chance(m.id, 65));
    if (p.hard > 0) crowd::knock(s, {p.nx, p.nz}, m.yaw, p.hard);
    if (p.touch) {
        s.touch = p.touch;
        s.aware = 1;                                        // now he knows
        s.met = true;
        s.eyes = 1.f + .8f * chance(m.id, 66);
        s.rest = 2.f + 1.5f * chance(m.id, 65);
        const bool stands = m.halt || (m.doing != Walk && m.doing != Hurry && m.doing != Run);
        if ((p.touch == crowd::RunInto || p.hard>.2f) && stands && !(m.extra & (Child | Old_)) && m.doing != Lean && m.doing != WaitKerb && m.fear <= 0) {
            const crowd::V2 f = crowd::ahead_of(m.yaw), r = crowd::right_of(f), n{p.nx, p.nz};
            const float on = crowd::dot(n, f), side = crowd::dot(n, r);
            const bool hard = p.hard > .9f && on < -.5f;            // at a dash, and against his chest
            const float far_ = (hard ? .70f : .24f) * M;
            take_step(m, uint8_t(hard ? city::ActStaggered : fabsf(side) > fabsf(on) ? side > 0 ? city::ActJostledLeft : city::ActJostledRight : on > 0 ? city::ActJostledBack : city::ActJostledFront), p.nx * far_, p.nz * far_);
        }
    }
}
void Walkers::sense(Man& m, int me, const Scene& w, float dt) {
    crowd::Nearby& s = m.by;
    const float dx = w.px - m.x, dz = w.pz - m.z, d = hypotf(dx, dz);
    s.eyes = (std::max)(0.f, s.eyes - dt);
    s.back = (std::max)(0.f, s.back - dt);
    s.smile = (std::max)(0.f, s.smile - dt);
    if (m.look == minds::LookLara && m.act != minds::kActNone) { s.aware = 1; return; }
    const float speed = hypotf(w.pvx, w.pvz);
    float view = crowd::in_view(dx, dz, m.yaw);
    // Steps that run up behind him: some look round, each once for that run.
    if (view <= 0 && speed > 2.6f * M && d < 4 * M && s.back <= 0 && s.aware < .5f && -(w.pvx * dx + w.pvz * dz) > .7f * d * speed && (tick_ + uint32_t(me)) % 12 < uint32_t(m.every))
        if (chance(m.id ^ (tick_ / 240) * 7919u, 67) < .3f && dice_.unit() < .45f) { s.back = .9f; s.eyes = .9f; }
    if (s.back > 0) view = (std::max)(view, .8f);
    const uint8_t act = m.act != minds::kActNone ? m.act : m.as;
    const float heed = heeds(m.doing, act) * (m.with >= 0 ? .6f : 1.f);
    if (heed < .2f && d > .9f * M) view = 0;
    if (view > 0 && d > 1.6f * M && (s.aware <= 0 || (tick_ + uint32_t(me)) % 6 < uint32_t(m.every))) {
        // Somebody between them hides her; asked again five times a second.
        const int cx = int(m.x / kCell), cz = int(m.z / kCell), ex = int(w.px / kCell), ez = int(w.pz / kCell);
        for (int i = (std::max)((std::min)(cx, ex), 0); view > 0 && i <= (std::min)((std::max)(cx, ex), kCells - 1); ++i)
            for (int j = (std::max)((std::min)(cz, ez), 0); view > 0 && j <= (std::min)((std::max)(cz, ez), kCells - 1); ++j)
                for (int32_t k = cell_[size_t(i) * kCells + size_t(j)]; k >= 0; k = next_[k]) {
                    if (k == me) continue;
                    const Man& o = men_[k];
                    const float t = ((o.x - m.x) * dx + (o.z - m.z) * dz) / (d * d);
                    if (t < .12f || t > .9f || !on_his_feet(o.doing)) continue;
                    if (fabsf((o.x - m.x) * dz - (o.z - m.z) * dx) < .17f * M * d) { view = 0; break; }
                }
        if (view <= 0) s.hidden = 6;
    } else if (s.hidden > 0) { s.hidden -= m.every; view = 0; }
    if (view > 0) s.aware = (std::min)(1.f, s.aware + view * heed * dt / manners(m.id, m.extra).delay);
    else if (d > 1.2f * M) s.aware = (std::max)(0.f, s.aware - dt / 2.5f);
}
crowd::V2 Walkers::gives(Man& m, int me, const Scene& w, float dt, float px, float pz, float room_left, float room_right) {
    crowd::Nearby& s = m.by;
    crowd::V2 go{px, pz};
    const float dx = w.px - m.x, dz = w.pz - m.z, d = hypotf(dx, dz);
    if (d > 7 * M) { s.u = 0; s.turned *= .8f; return go; }
    // It is her he wants: an umbrella held over her, a name to be written down, a word from the police. He goes up to her.
    if (m.goal && hypotf(m.gx - w.px, m.gz - w.pz) < 2 * M) { s.u = 0; s.side = 0; s.turned *= .8f; return go; }
    if (!view_.running()) { // JOY q_folk
        s.turned*=.8f;
        const float prefer=m.partner_side ? m.partner_side : room_left>room_right+.4f*M ? -1.f : room_right>room_left+.4f*M ? 1.f : m.id&1 ? -1.f : 1.f;
        const auto path=m.bend.guide(view_,{-dx/M,-dz/M},go*(1/M),m.outer ? 2.43f : view_.still() ? 1.39f : 1.58f,dt,prefer);
        s.u=crowd::size(path-go*(1/M));
        if (s.u>.12f) { s.aware=1; if (d>3*M) s.eyes=.6f; }
        return path*M;
    }
    const crowd::Body he = body(me);
    const crowd::Her her{w.px, w.pz, w.pvx, w.pvz};
    const float was = s.side;
    const bool gave = crowd::give(s, manners(m.id, m.extra), he, her, go, room_left, room_right, dt);
    if (gave && d < 2.2f * M && s.eyes <= 0 && chance(m.id, 68) < .4f) s.eyes = .7f;         // a look, and past
    // Both to the same side: he stops short, and it is the other one now.
    if (gave && was != 0 && d < 1.7f * M && s.swaps < 1 && s.given > .10f) {
        const float speed = hypotf(w.pvx, w.pvz), l = hypotf(px, pz);
        if (speed > .5f * M && l > 1) {
            const float rx = pz / l, rz = -px / l;                  // his right
            const float hers = (w.pvx * rx + w.pvz * rz), off = dx * rx + dz * rz;
            if (hers * s.side > .28f * M && fabsf(off) < .25f * M) { s.side = -s.side; s.given = 0; s.swaps = 1; s.smile = 1.8f; s.eyes = 1.8f; }
        }
    }
    if (s.smile > 1.3f) go = go * .35f;
    // He has run up against her: no further that way until he is past.
    if (s.rest > 0 && d < .75f * M && go.x * dx + go.z * dz > 0) { const float in = (go.x * dx + go.z * dz) / d; go.x -= dx / d * in * .8f; go.z -= dz / d * in * .8f; }
    return go;
}
float Walkers::lets_go(Man& m, const Man& a, const Scene& w, float dt) {
    crowd::Nearby& s = m.by;
    const crowd::V2 mid{(m.x + a.x) / 2, (m.z + a.z) / 2}, to{w.px - mid.x, w.pz - mid.z};
    const crowd::Pass p = crowd::pass(to, {w.pvx - a.vx, w.pvz - a.vz});
    const bool sees = (s.aware >= 1 || a.by.aware >= 1) && to.x * a.vx + to.z * a.vz > 0;
    const bool now = sees && p.in < 1.9f && p.off < 1.0f * M && chance(m.id, 72) < .7f;
    if (now) s.behind_ = 1.3f;                              // and a second longer than need be
    else s.behind_ = (std::max)(0.f, s.behind_ - dt);
    s.file = ease(s.file, s.behind_ > 0 ? 1.f : 0.f, dt * (s.behind_ > 0 ? 1.1f : .6f));
    return s.file * s.file * (3 - 2 * s.file);
}
void Walkers::take_step(Man& m, uint8_t act, float x, float z) {
    crowd::Nearby& s = m.by;
    s.step = act;
    s.step_t = s.step_done = 0;
    s.step_x = x; s.step_z = z;
}
void Walkers::go_step(Man& m, int me, const Scene& w, float dt) {
    crowd::Nearby& s = m.by;
    s.step_t += dt;
    float lasts = 1.f, share = clampf(s.step_t / .75f, 0.f, 1.f);
    share *= share * (3 - 2 * share);
    if (w.stepped) share = clampf(w.stepped(out_[size_t(me)], s.step, s.step_t, lasts), 0.f, 1.f);
    const float more = (std::max)(0.f, share - s.step_done), nx = m.x + s.step_x * more, nz = m.z + s.step_z * more, l = (std::max)(hypotf(s.step_x, s.step_z), 1.f);
    if (more > 0 && can_stand(me, nx + s.step_x / l * .1f * M, nz + s.step_z / l * .1f * M, w)) { m.x = nx; m.z = nz; }
    s.step_done = (std::max)(s.step_done, share);
    s.rest = (std::max)(s.rest, 1.2f);
    if (s.step_t >= lasts) s.step = 0xFF;
}
void Walkers::touched(Man& m, int me, const Scene& w, float dt) {
    crowd::Nearby& s = m.by;
    const float dx = w.px - m.x, dz = w.pz - m.z, d = hypotf(dx, dz);
    if (m.doing == Away || !on_his_feet(m.doing)) { s.ex = s.ez = s.px = s.pz = 0; return; }
    s.rest = (std::max)(0.f, s.rest - dt);
    const bool stands = m.halt || (m.doing != Walk && m.doing != Hurry && m.doing != Run);
    if (stands && m.fear <= 0 && view_.running()) {
        const crowd::Manners how = manners(m.id, m.extra);
        const float most = m.doing == Browse || m.doing == Queue || m.doing == Talk ? .22f : (std::min)(.40f, how.most * 1.3f);
        crowd::V2 by, way;
        const bool own = !(m.extra & Child) && s.step == 0xFF && m.doing != Lean;       // grown-ups have a motion for it
        if (crowd::aside(s, how, body(me), {w.px, w.pz, w.pvx, w.pvz}, most, chance(m.id ^ tick_, 69) < .5f, [&](float x, float z) { return can_stand(me, x, z, w); }, by, dt, own ? &way : nullptr) && s.eyes <= 0 && chance(m.id, 68) < .5f) s.eyes = .8f;
        if (way.x != 0 || way.z != 0) {
            const crowd::V2 r = crowd::right_of(crowd::ahead_of(m.yaw));
            take_step(m, uint8_t(way.x * r.x + way.z * r.z > 0 ? city::ActAsideRight : city::ActAsideLeft), way.x, way.z);
        }
        if (s.step == 0xFF) { m.x += by.x; m.z += by.z; }
        if (s.u != 0 || s.step != 0xFF) s.rest = (std::max)(s.rest, 1.5f + chance(m.id, 65));
    }
    if (s.step != 0xFF) { if (stands) go_step(m, me, w, dt); else s.step = 0xFF; }
    // Her hand, her shoulder: it takes him along and lets him go again.
    const float ax = s.px - s.ex, az = s.pz - s.ez, l = hypotf(ax, az), most = (s.hit ? 48.f : s.px != 0 || s.pz != 0 ? 14.f : 4.f) * M * dt, k = l > most ? most / l : 1.f;
    s.ex += ax * k; s.ez += az * k;
    s.px = s.pz = 0;
    s.hit = false;
    if (s.ex * s.ex + s.ez * s.ez > 4) {
        const float nx = m.x + s.ex * dt, nz = m.z + s.ez * dt, e = hypotf(s.ex, s.ez);
        if (can_stand(me, nx + s.ex / e * .1f * M, nz + s.ez / e * .1f * M, w)) { m.x = nx; m.z = nz; } else s.ex = s.ez = 0;
    } else s.ex = s.ez = 0;
    // He has walked into her: it is he who stops. While she only stands he also gets out of her, along her shoulder.
    if (d < .9f * M && m.doing != Lean) {
        const bool still = w.pvx * w.pvx + w.pvz * w.pvz < .0625f * M * M;
        crowd::Body she = crowd::grown(w.px, w.pz, w.pyaw - w.pturned);
        she.half = .10f * M; she.deep = .11f * M;
        const crowd::Gap q = crowd::gap(she, body(me));
        const float over = -q.d - (still ? .005f : .015f) * M;
        if (over > 0) {
            const float go = (std::min)(over, (still ? 2.4f : 1.2f) * M * dt), side = q.n.x * m.vz - q.n.z * m.vx > 0 ? 1.f : -1.f;
            const float tries[3][2] = {{q.n.x, q.n.z}, {q.n.x * .5f - q.n.z * .87f * side, q.n.z * .5f + q.n.x * .87f * side}, {q.n.x * .5f + q.n.z * .87f * side, q.n.z * .5f - q.n.x * .87f * side}};
            for (const auto& t : tries) if (can_stand(me, m.x + t[0] * go, m.z + t[1] * go, w)) { m.x += t[0] * go; m.z += t[1] * go; break; }
            s.aware = 1;
            if (still && s.eyes <= 0) s.eyes = 1;
        }
        if (q.d < .01f * M) {                               // and what of his step still leads into her
            const float in = m.vx * q.n.x + m.vz * q.n.z, hers = still ? 0.f : (std::min)(0.f, w.pvx * q.n.x + w.pvz * q.n.z);
            if (in < hers) { m.vx -= q.n.x * (in - hers); m.vz -= q.n.z * (in - hers); }
        }
    }
    crowd::swing(s, dt);
    // Gone by: some turn head and shoulders after whoever that was.
    if (s.after > 0) s.after = (std::max)(0.f, s.after - dt);
    else if (s.met && stands && d > .7f * M && d < 3 * M) {
        const crowd::V2 f = crowd::ahead_of(m.yaw), r = crowd::right_of(f);
        if (dx * f.x + dz * f.z < .2f * d) {
            s.met = false;
            if (chance(m.id ^ (tick_ / 900), 70) < .45f) { s.after = 2.2f + chance(m.id, 71); s.round_ = dx * r.x + dz * r.z > 0 ? 1.f : -1.f; s.eyes = (std::max)(s.eyes, s.after); }
        }
    }
}
