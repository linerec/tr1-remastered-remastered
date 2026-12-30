// When something terrible has happened in the street. Part of city_mind_act.cpp.
//
// Most people are decent and composed, and nobody of them stands about chatting three metres from it. In the first seconds they
// start, and look. Whoever has a child with him takes it away at once. Most draw back, at a walk or a hurried one, and turn round
// ten or twenty metres off, or do not turn round at all; a few run. One goes to him if there is anybody who can, one keeps the
// others off, one looks for a telephone. Then there is a ring; it thins out within a minute or two. Whoever comes along later finds
// no way through the middle (city_walk_off.inl), stands a while or does not, and goes round.
//
// It is one line for the place and a few bytes for everybody who was there. What he does follows from his temper, not from dice
// thrown anew: asked twice it is the same.
enum Lot : uint8_t { LNone, LRing, LOff, LChild, LRun, LHelp, LKeep, LCall, LPass };        // what falls to him
enum Phase : uint8_t { PStart, PLook, PGo, PRing, PUp, PDown, PKneel, PRise, PCover, PRang, PLeave, PGone };
struct Alarm {
    uint32_t deed = 0, dead = ~0u;
    float x = 0, z = 0;
    double at = -1e9, last = -1e9, ends = 0;                // seconds; last: the last shot
    bool hers = false, cast = false;
    uint8_t asked = 0;
    bool rang = false;                                      // the station knows
    bool alive = false;                                     // he is only hurt
    uint32_t help = ~0u, keep = ~0u, call = ~0u;
};
constexpr int kAlarms = 6;
constexpr double kShotLasts = 75;                           // seconds until a shot that hit nobody is over
constexpr float kFind = 21;                                 // metres from which one who comes along later sees what lies there
Alarm alarm_[kAlarms];

bool busy(const Slot& a) { return a.al && a.phase != PRing && a.phase < PLeave; }
Alarm* alarm_of(uint32_t deed) { if (deed) for (Alarm& q : alarm_) if (q.deed == deed) return &q; return nullptr; }
Alarm* alarm_near(float x, float z, float reach) {
    Alarm* best = nullptr;
    for (Alarm& q : alarm_) if (q.deed) { const float d = metres(q.x, q.z, x, z); if (d < reach) { reach = d; best = &q; } }
    return best;
}
bool lies(const Alarm& q) { return q.dead != ~0u; }         // there is somebody on the ground
bool dangerous(const Alarm& q) { return q.hers && (g.now.seconds - q.last < 14 || (g.now.armed && g.now.seconds - q.last < 90)); }
bool with_child(int i) {
    const auto& w = body(i);
    if (person(slot[size_t(i)].who).age < 18) return true;
    for (int k = 0; k < int(slot.size()); ++k) if (slot[size_t(k)].who != ~0u && (body(k).with == i || w.with == k || (w.with >= 0 && body(k).with == w.with)) && person(slot[size_t(k)].who).age < 18) return true;
    return false;
}
float inner(const Alarm& q) {                               // nobody passes nearer than this
    const float t = float(g.now.seconds - q.at); // FEEL: space for the ambulance and a closer ring when safe
    return !lies(q) ? 0.f : q.alive && !dangerous(q) ? 3.2f : t < 90 ? 9.5f : (std::max)(5.5f, 9.5f - (t - 90) * .03f);
}
// The first of those who saw it brings the scene with him. A shot and the one it hit are one thing; so is the next shot.
Alarm* alarm_for(uint32_t number, const Deed& d) {
    if (Alarm* q = alarm_of(number)) return q;
    const double now = g.now.seconds;
    Alarm* old = alarm_near(d.x, d.z, 45);
    if (d.kind == Shot && old && lies(*old)) {              // again
        old->last = now;
        old->ends = (std::max)(old->ends, now + 60);
        return old;
    }
    if (d.kind == Shot && old) { old->x = d.x; old->z = d.z; old->last = now; old->ends = now + kShotLasts; return old; }
    const bool body_ = d.kind == Killed || d.kind == KnockedDown;
    Alarm* q = old && body_ && !lies(*old) ? old : nullptr;
    for (Alarm& k : alarm_) if (!q && !k.deed) q = &k;
    if (!q) { q = alarm_; for (Alarm& k : alarm_) if (k.at < q->at) q = &k; }
    const uint32_t was = q->deed;
    const double lastShot = old == q ? old->last : -1e9; // FEEL: preserve a shot preceding the injury
    if (was) for (Slot& a : slot) if (a.al == was) a.al = old == q ? number : 0;
    *q = Alarm();
    q->deed = number;
    q->x = d.x; q->z = d.z;
    q->at = q->last = now;
    q->ends = now + (body_ ? 1500 : kShotLasts);
    q->alive = d.kind == KnockedDown;
    if (q->alive && !g.now.armed && !g.now.riding) q->last = lastShot; // FEEL: no moving gun cordon for an unarmed fall
    q->dead = body_ && d.to != kLara && d.to != kNobody ? as_citizen(d.to) : ~0u;
    q->hers = d.who == kLara;
    return q;
}
// He sees it (part 1), or only hears it.
void startles(int i, uint8_t part, uint32_t number, const Deed& d, float far_) {
    Slot& a = slot[size_t(i)];
    Alarm* q = alarm_for(number, d);
    const double now = g.now.seconds;
    if (a.play >= 0) end_play(a.play);
    a.group = 0;
    a.looked = -1e9;
    const float r = share(a.who, number);
    if (a.al == q->deed && a.lot != LNone) {                // once more: whoever is still near goes further, and faster
        if (now - q->at < 1.5 || a.lot == LRun || (a.phase >= PUp && a.phase <= PCover && !dangerous(*q))) return;
        a.phase = PGo;
        a.keep = far_ + 8 + 8 * r;
        a.haste = 1;
        a.due = now + .1 + .6 * r;
        call_[size_t(i)] = 1;
        return;
    }
    a.al = q->deed;
    a.lot = LNone;
    a.phase = PStart;
    a.saw = part == 1;
    a.stays = a.own = false;
    a.haste = 0;
    a.due = now + (part == 1 ? .12 + .55 * r : .3 + .9 * r) + .012 * far_;
    q->cast = false;
    call_[size_t(i)] = 1;
}
// The next telephone somebody has before him: a box counts for nearer than a shop's. way: metres, by the eye; most: what is
// farther is of no use, and not looked for.
int telephone(const Alarm& q, int i, float& way, float most = 1e9f) {
    using namespace traffic;
    const auto& at = g.world.net->places;
    const float x = px[size_t(i)], z = pz[size_t(i)], now = metres(x, z, q.x, q.z);
    int best = -1;
    way = 1e9f;
    for (int turn = 0; turn < 2; ++turn) {
        const float reach = turn ? (std::min)(30.f, most - 8) : (std::min)(45.f, most);
        if (reach <= 0) continue;
        const int p = find_place(x, z, reach, [&](int k) {
            const Place& o = at[size_t(k)];
            if (turn ? o.kind != Pub && o.kind != Cafe && o.kind != Shop : o.kind != Phone) return false;
            // Not beside it, and not past it: the point of his way that comes nearest to it.
            const float dx = o.x - x, dz = o.z - z, l = (std::max)(dx * dx + dz * dz, 1.f), f = clamp(((q.x - x) * dx + (q.z - z) * dz) / l, 0.f, 1.f);
            if (metres(o.x, o.z, q.x, q.z) < 10.5f || metres(x + dx * f, z + dz * f, q.x, q.z) < (std::min)(now - .5f, 9.5f)) return false;
            return same_side(x, z, o.x, o.z) && g.world.net->sees(x, z, o.x, o.z);
        });
        if (p < 0) continue;
        const float d = metres(at[size_t(p)].x, at[size_t(p)].z, x, z) + (turn ? 8.f : 0.f);
        if (d < way) { way = d; best = p; }
    }
    return best;
}
// Who does what. All who were there at once, for it is one who goes to the telephone and not eleven.
void cast(Alarm& q) {
    q.cast = true;
    bool managed = false;
    for (const auto& c : focus::town().groups) if (c.type && c.event.deed == q.deed) managed = true;
    struct Best { int i = -1; float v = 0; } help, keep, call;
    int all = 0, run = 0, there_ = 0;
    for (const Slot& a : slot) there_ += a.al == q.deed;
    const int many = int(slot.size());
    std::fill(kids.begin(), kids.end(), uint8_t(0));
    for (int i = 0; i < many; ++i) if (slot[size_t(i)].who != ~0u && person(slot[size_t(i)].who).age < 18) { kids[size_t(i)] = 1; if (there(body(i).with)) kids[size_t(body(i).with)] = 1; }
    for (int i = 0; i < many; ++i) if (there(i) && there(body(i).with) && kids[size_t(body(i).with)]) kids[size_t(i)] = 1;
    for (int i = 0; i < many; ++i) {                        // nobody goes away and leaves the one he came with
        Slot& a = slot[size_t(i)];
        const int l = a.who != ~0u ? body(i).with : -1;
        if (!there(l) || a.lot != LNone) continue;
        Slot& b = slot[size_t(l)];
        Slot &from = a.al == q.deed ? a : b, &to = a.al == q.deed ? b : a;
        if (from.al != q.deed || to.al == q.deed) continue;
        if (to.play >= 0) end_play(to.play);
        to.al = q.deed; to.lot = LNone; to.phase = PStart; to.group = 0; to.saw = false; to.haste = 0;
        to.due = from.due + .5 + .5 * share(to.who, q.deed);
        call_[size_t(&to - slot.data())] = 1;
    }
    for (int i = 0; i < many; ++i) {
        Slot& a = slot[size_t(i)];
        if (a.al != q.deed || a.lot != LNone) continue;
        const Person p = person(a.who);
        // As afraid as he was, and more the nearer he is; what it has really done to him his next look says.
        const float d = metres(px[size_t(i)], pz[size_t(i)], q.x, q.z), r = share(a.who, q.deed ^ 0x51), fear = clamp(a.s.feel[Fear] + 62 - 1.2f * d, 0, 100);
        const auto& w = body(i);
        const bool follows = w.with >= 0, alone = !follows && follower[size_t(i)] < 0;
        a.keep = 10.5f + 9 * share(a.who, q.deed ^ 0x52) - .03f * (float(p.cou) - 50) + (lies(q) ? 0.f : 8.f);
        a.lot = LRing;
        ++all;
        if (kids[size_t(i)]) { a.lot = LChild; a.keep = 32 + 8 * r; a.haste = 1; if (a.due > g.now.seconds) a.due -= .45 * (a.due - g.now.seconds); continue; }
        if (follows) continue;
        if (managed) { a.lot = d < 16 ? LRun : LOff; a.haste = 1; continue; }                              // he goes where the other goes
        // Panic is rare: one who is afraid by nature, and near it, and has nobody beside him.
        const float nerve = .55f * p.cou + .25f * p.courtesy - .22f * fear + 26 * r + .5f * (std::min)(d, 20.f);
        if (alone && p.age >= 18 && p.age < 72 && !(p.flags & Medic) && nerve < (there_ < 9 ? 22 : 33) && run <= all / 28) { a.lot = LRun; ++run; continue; } // FEEL
        if (r < .40f + .004f * (50 - float(p.cou)) + (w.purpose == walkers::ToWork || w.purpose == walkers::ToSchool ? .16f : 0.f) + (lies(q) ? 0.f : .2f)) { a.lot = LOff; a.keep = 26 + 12 * share(a.who, q.deed ^ 0x53); }
        a.haste = d < 9 || share(a.who, q.deed ^ 0x54) < .18f + .004f * fear;
        const bool can = a.saw && p.age > 17 && p.age < 68 && !(p.limits & (citizens::Knees | citizens::Back)) && d < 24; // FEEL: the nurse may already be beside him
        if (!can || !lies(q)) continue;
        const bool police = p.flags & Police, medic = (p.flags & Medic) != 0;
        const float brave = .8f * p.cou + .5f * p.war + (police ? 40.f : 0.f) + (medic ? 70.f : 0.f) - .9f * d - .15f * fear + 14 * r, firm = p.cou + (police ? 90.f : 0.f) + (medic ? 10.f : 0.f) + .2f * p.agg - 1.1f * d + 16 * r;
        const Tie* t = nullptr;
        const int n = ties(a.who, &t);
        bool own = false;
        for (int k = 0; k < n; ++k) own = own || (t[k].who == q.dead && (t[k].kind == TMate || t[k].kind == TChild || t[k].kind == TParent || t[k].kind == TSibling || t[k].kind == TLove || t[k].kind == TFriend || t[k].kind == TKin) && t[k].close > 28);
        if (own) { a.lot = LHelp; a.own = true; continue; }              // it is his own: nobody holds him
        if (brave > help.v && brave > 58) { if (help.v > keep.v) keep = help; help = {i, brave}; }
        else if (firm > keep.v && firm > 56) keep = {i, firm};
        if (p.age < 64 && !medic && !police) { const float v = 60 + .4f * p.cou + 10 * r - (d < 5 ? 14.f : 0.f); if (v > call.v && i != help.i && i != keep.i) call = {i, v}; }
    }
    const auto part = [&](Best b, uint8_t lot, uint32_t& who) { if (b.i < 0 || who != ~0u) return; Slot& a = slot[size_t(b.i)]; a.lot = lot; who = a.who; a.haste = 1; };
    if (keep.i == help.i) keep.i = -1;
    if (call.i == help.i || call.i == keep.i) call.i = -1;
    part(help, LHelp, q.help);
    part(keep, LKeep, q.keep);
    if (keep.i >= 0) slot[size_t(keep.i)].keep = 6.4f;
    // Somebody who sees a telephone box, or a shop that has one behind the counter, and need not go past it to get there.
    if (call.i >= 0 && q.call == ~0u) {
        float least = 1e9f;
        int to = -1;
        for (int i = 0; i < many; ++i) {
            const Slot& a = slot[size_t(i)];
            if (a.al != q.deed || (a.lot != LRing && a.lot != LOff) || !a.saw || body(i).with >= 0) continue;
            const float off_ = metres(px[size_t(i)], pz[size_t(i)], q.x, q.z);
            const Person p = person(a.who);
            if (off_ > 26 || p.age < 18 || p.age > 66 || p.cou < 40) continue;
            float way = 0;
            const int at = telephone(q, i, way, least - (off_ < 4 ? 8.f : 0.f));
            if (at >= 0 && way + (off_ < 4 ? 8.f : 0.f) < least) { least = way + (off_ < 4 ? 8.f : 0.f); to = at; call.i = i; }
        }
        if (to >= 0) { part(call, LCall, q.call); slot[size_t(call.i)].place = int16_t(to); }
    }
}
// What one does standing there: nearly all of it is standing, and looking.
Move stands_there(int i, const Alarm& q, double until) {
    using namespace city;
    Slot& a = slot[size_t(i)];
    const auto& w = body(i);
    const double t = g.now.seconds - q.at;
    const uint32_t turn = uint32_t(t / 5 + 3 * share(a.who, 0x61));      // something else every five seconds or so
    const float r = share(a.who, q.deed ^ turn * 977u), sorrow = a.s.feel[Sorrow];
    const int32_t it = kDeedAt | int32_t(q.deed & 0xFFFFFF);
    Move m = {ActStand, a.manner, LookAt, it, float((std::min)(until - g.now.seconds, 5 - std::fmod(t + 15 * double(share(a.who, 0x61)), 5.) + .05)), 0};
    if (m.seconds < .3f) m.seconds = .3f;
    m.up = w.doing != walkers::Sit && !a.stays;
    if (a.lot == LKeep) { m.act = uint8_t(r < .34f ? ActCalm : r < .6f ? ActLookRound : ActStand); if (r > .3f && r < .75f) { m.look = LookAround; m.at = kNoWhere; } return m; }
    if (person(a.who).age < 18) { m.act = ActHearNervous; return m; }
    if (r < .17f) m.act = ActAghast;
    else if (r < .36f) m.act = ActFrozen;
    else if (r < .50f) m.act = ActHearNervous;
    else if (r < .62f) m.act = ActHearSad;
    else if (r < .66f) { m.act = ActNo; m.look = LookDown; m.at = kNoWhere; }
    else if (r < .69f && sorrow > 26) { m.act = ActGrief; m.look = LookDown; m.at = kNoWhere; }
    else if (r < .74f && q.hers && to_her(i) < 34) { m.look = LookLara; m.at = kNoWhere; }
    else if (r < .84f) {                                     // low words with the one beside him
        const int o = w.with >= 0 ? w.with : int(follower[size_t(i)]);
        int by = there(o) ? o : -1;
        float least = 1.9f;
        for (int k = 0; by < 0 && k < int(slot.size()); ++k) if (k != i && slot[size_t(k)].al == a.al && metres(px[size_t(k)], pz[size_t(k)], px[size_t(i)], pz[size_t(i)]) < least) by = k;
        if (by >= 0) { m.act = share(a.who, turn) < .5f ? ActTalkSad : ActTalkNervous; m.at = kSlotAt | by; }
    }
    if (w.doing == walkers::Sit) m.act = seated(m.act);
    return m;
}
void instead(Alarm& q) {                                    // the next one who could, and stands nearest
    q.help = ~0u;
    if (++q.asked > 3) return;
    int best = -1;
    float most = 40;
    for (int i = 0; i < int(slot.size()); ++i) {
        const Slot& a = slot[size_t(i)];
        if (a.al != q.deed || (a.lot != LRing && a.lot != LKeep) || a.phase > PRing || a.haste & 4 || a.play >= 0 || body(i).with >= 0) continue;
        const Person p = person(a.who);
        if (p.age < 18 || p.age > 67) continue;
        const float v = .8f * p.cou + .5f * p.war - 1.6f * metres(px[size_t(i)], pz[size_t(i)], q.x, q.z) + (p.flags & (Police | Medic) ? 40.f : 0.f);
        if (v > most) { most = v; best = i; }
    }
    if (best < 0) return;
    Slot& a = slot[size_t(best)];
    if (a.who == q.keep) q.keep = ~0u;
    q.help = a.who;
    a.lot = LHelp; a.phase = PGo; a.since = g.now.seconds; a.haste = 1;
    call_[size_t(best)] = 1;
}
Move away(const Slot& a, const Alarm& q, float to) {
    Move m = {city::ActWalk, a.manner, LookAhead, kOffAt | kDeedAt | int32_t(q.deed & 0xFFFFFF), 1.6f, 0};
    m.off = to;
    m.haste = a.haste & 1;
    return m;
}
// Is it his to do something about that place now? Then m is what he does.
bool alarmed(int i, Move& m) {
    using namespace city;
    Slot& a = slot[size_t(i)];
    if (!a.al) return false;
    Alarm* q = alarm_of(a.al);
    if (!q) { a.al = 0; a.lot = LNone; return false; }
    if (!q->cast) cast(*q);
    // FEEL: no second pair of hands at the old point of impact.
    if (a.lot==LHelp && q->alive) for (auto& c : focus::town().groups)
        if (c.type && c.down && c.event.subject==q->dead && c.find(focus::Helper)>=0) {
            a.al=0; a.lot=LNone; return false;
        }
    const auto& w = body(i);
    const double now = g.now.seconds;
    const int32_t it = kDeedAt | int32_t(q->deed & 0xFFFFFF);
    const float d = metres(px[size_t(i)], pz[size_t(i)], q->x, q->z), h = q->hers ? to_her(i) : 99.f;
    // With somebody: where he goes she goes, and what she feels is her own.
    if (w.with >= 0 && there(w.with)) {
        const Slot& b = slot[size_t(w.with)];
        const bool leaves = b.al == a.al && (b.lot == LHelp || b.lot == LKeep || b.lot == LCall || b.lot == LRun);
        if (!leaves) {
            const uint8_t doing = body(w.with).doing;
            const bool moving = doing == walkers::Walk || doing == walkers::Hurry || doing == walkers::WaitKerb;
            if (now < a.due && a.phase == PStart) { m = {kActNone, a.manner, LookAhead, kNoWhere, float(a.due - now) + .02f, 0}; return true; }
            if (a.phase == PStart) a.phase = PLook;
            if (b.al != a.al || b.phase >= PLeave) { a.phase = PGone; return false; }
            if (moving) { m = {kActNone, a.manner, LookAhead, kNoWhere, .6f, 0}; if (b.lot == LChild && person(a.who).age < 11 && follower[size_t(w.with)] == i) m.as = ActChildAlong; }
            else { m = stands_there(i, *q, now + 3); m.up = false; m.seconds = (std::min)(m.seconds, .7f); if (b.phase <= PLook) m.act = uint8_t(share(a.who, a.al) < .5f ? ActFrozen : ActHearNervous); }
            return true;
        }
        if (a.lot == LRing && a.phase == PLook) a.phase = PGo;
    }
    const float r = share(a.who, q->deed ^ 0x71);
    switch (a.phase) {
    case PStart: {
        if (now < a.due) { m = {kActNone, a.manner, LookAhead, kNoWhere, float(a.due - now) + .02f, 0}; return true; }
        // How long he looks before he knows what he sees.
        const double looks = a.lot == LChild ? .45 + .6 * r : a.lot == LRun ? .5 + .9 * r : a.lot == LOff ? .9 + 1.7 * r : a.lot == LHelp ? 1.5 + 2.2 * r : a.lot == LPass ? .8 + 1.2 * r : (d < 5 ? .9 + 1.2 * r : 1.4 + 2.8 * r);
        a.phase = PLook;
        a.since = now;
        a.due = now + looks;
    }
    [[fallthrough]];
    case PLook:
        if (now < a.due) {
            const bool first = now - a.since < 1.3 && d < 11 && a.saw && r < .5f;
            uint8_t act = !a.saw ? uint8_t(ActLookRound) : first ? uint8_t(ActStepBack) : r < .3f || (r > .5f && r < .8f) ? uint8_t(ActFrozen) : r > .9f ? uint8_t(ActAghast) : uint8_t(ActHearNervous);
            if (w.doing == walkers::Sit) act = seated(act);
            m = {act, a.manner, LookAt, it, float((std::max)(.1, (std::min)(a.due - now, first ? 1.3 - (now - a.since) : 9.))), 0};
            m.up = w.doing != walkers::Sit;
            return true;
        }
        a.phase = PGo;
        a.since = now;
        // From across the square one stays where one sits, or behind one's counter, and looks.
        if (a.lot == LRing && lies(*q) && ((w.doing == walkers::Sit && d > 13 && r < .6f) || (w.purpose == walkers::ToWork && w.place >= 0 && (w.doing == walkers::Stand || w.doing == walkers::Browse) && d > 8 && !dangerous(*q)))) { a.keep = 0; a.stays = true; }
        [[fallthrough]];
    case PGo: {
        const bool gets = w.arrived && now - a.since > .3;                 // no further that way, or there
        switch (a.lot) {
        case LRun:
            a.phase = PGone;
            m = {ActFlee, a.manner, LookAhead, it, 1, 0};
            m.up = true;
            return true;
        case LCall:
            if (a.place < 0 || now - a.since > 70) { a.lot = LRing; a.keep = 14; m = away(a, *q, a.keep); return true; }
            if (now - a.since > 20 && !(a.haste & 2)) {     // further than he thought: what is nearer by now
                float way = 0;
                const int other = telephone(*q, i, way);
                a.haste |= 2;
                if (other >= 0) a.place = int16_t(other);
            }
            if (gets) { a.phase = PRang; a.due = now + 15 + 9 * r; a.since = now; break; }
            m = {uint8_t(ActWalk), a.manner, LookAhead, kPlaceAt | a.place, 70, 0};
            m.haste = 1;
            m.up = true;
            return true;
        case LHelp: {
            // Not while she stands over him with a pistol in her hand, unless it is his own.
            const bool clear = !g.now.armed && (a.own || !dangerous(*q) || now - q->last > 6);
            if (!clear) { if (d < 6.2f && !gets) { m = away(a, *q, 6.8f); return true; } m = stands_there(i, *q, now + 1.5); m.seconds = (std::min)(m.seconds, 1.5f); return true; }
            a.phase = PUp;
            a.since = now;
            break;
        }
        default: {
            const bool near_her = h < 6.5f && dangerous(*q);
            if (gets || (d >= a.keep && !near_her)) {
                a.phase = a.lot == LRing || a.lot == LKeep || a.lot == LPass ? PRing : PGone;
                a.haste = uint8_t(gets && d < a.keep - 1 && !near_her ? 8 : 0);           // 8: cornered
                a.since = now;
                // Most have seen enough in half a minute; a few would stand there till dark.
                const float k = share(a.who, q->deed ^ 0x72);
                a.due = now + (a.lot == LKeep ? 70 + 70 * k : a.lot == LPass ? 4 + 13 * k : lies(*q) ? 14 + 34 * k + 130 * k * k * k * k * k : 3 + 6 * k);
                if (w.purpose == walkers::ToWork && lies(*q) && w.place >= 0 && a.lot == LRing && g.world.net->places[size_t(w.place)].kind == traffic::Stall) a.due = (std::max)(a.due, q->at + 100 + 60 * k);         // his stall is there
                break;
            }
            m = away(a, *q, (std::max)(a.keep, near_her ? d + 5 : 0.f));
            if (a.lot == LChild && follower[size_t(i)] >= 0 && person(slot[size_t(follower[size_t(i)])].who).age < 11) m.as = ActWithChild;
            return true;
        }
        }
        if (a.phase == PGone) return false;
        return alarmed(i, m);
    }
    case PRing:
        if (now - a.since < 1 && lies(*q) && a.lot == LRing && w.with < 0 && w.doing != walkers::Sit && r < .34f && !(a.haste & 2)) {        // two who hold each other; a hat taken off
            a.haste |= 2;
            if (draw(i, W_deeds + Groups_ + group_of(Killed), 1, it)) { m = doing(a.play, 0); return true; }
        }
        if (a.lot == LKeep && d > 10.5f && now - a.since > 3 && (h > 6 || !q->hers) && !a.stays && !(a.haste & 4)) { a.haste |= 4; a.phase = PUp; a.since = now; return alarmed(i, m); }       // nearer, to keep the others off
        if (now >= a.due && a.stays) { a.phase = PGone; a.stays = false; return false; }
        if (now >= a.due) { a.phase = PLeave; a.keep = d + 9 + 9 * r; a.since = now; return alarmed(i, m); }
        // She comes nearer: they give way.
        if ((h < 5.5f && q->hers && (dangerous(*q) || r < .6f)) || (d < inner(*q) - .3f && lies(*q) && a.lot != LKeep && !(a.haste & 8))) {
            if (now - a.since > 1.5) { a.phase = PGo; a.since = now; a.keep = (std::max)(d + 4.5f, 9.f); a.haste = h < 4; m = away(a, *q, a.keep); return true; }
        }
        m = stands_there(i, *q, a.due);
        return true;
    case PUp:                                                // to him who lies there
        if (now - a.since > 40) { a.lot = LRing; a.phase = PRing; a.due = now + 20; m = stands_there(i, *q, a.due); return true; }
        if (d < 1.4f || (w.arrived && d < 3.4f)) { a.phase = PDown; a.due = now + 2.3; a.since = now; return alarmed(i, m); }
        if (a.lot == LKeep && d < 8.5f) { a.phase = PRing; a.since = now; a.due = now + 70 + 70 * r; m = stands_there(i, *q, a.due); return true; }
        if (d < 9.5f && g.world.net->sees(px[size_t(i)], pz[size_t(i)], q->x, q->z)) { m = {uint8_t(ActWalk), a.manner, LookAt, it, 1.2f, 0}; m.up = m.into = true; m.haste = 1; return true; }
        if (w.arrived && now - a.since > .1) {              // no way there from where he stands: somebody else, then
            const bool helps = a.lot == LHelp;
            a.lot = LRing; a.phase = PRing; a.since = now; a.haste = 4; a.due = now + 20 + 20 * r;
            if (helps && a.who == q->help) instead(*q);
            m = stands_there(i, *q, a.due);
            return true;
        }
        m = away(a, *q, -4.6f);
        m.haste = 1;
        m.into = true;
        return true;
    case PDown: case PKneel: case PRise: case PCover: {
        if (now >= a.due) {
            const bool bare = lies(*q) && !q->alive && !minds::covered(q->dead);
            a.phase = a.phase == PDown ? PKneel : a.phase == PKneel ? PRise : a.phase == PRise && bare && !a.own ? PCover : PGone;
            a.since = now;
            a.due = now + (a.phase == PKneel ? (a.own ? 40 + 40 * r : 13 + 13 * r) : a.phase == PRise ? 2.3 : 4.5);
            if (a.phase == PGone) { a.lot = LKeep; a.phase = PGo; a.keep = 6.4f; a.haste = 0; m = away(a, *q, a.keep); return true; }          // there is nothing more to be done for him
        }
        m = {uint8_t(a.phase == PDown ? ActKneelDown : a.phase == PKneel ? ActKneel : a.phase == PRise ? ActKneelUp : ActCover), a.manner, LookAt, it, float(a.due - now) + .02f, 0};
        m.into = true;
        if (!q->alive && a.phase==PKneel) fight::grieve(a.who,q->x,q->z);
        if (q->alive || a.phase==PRise) fight::tending(a.who,m); // FEEL
        return true;
    }
    case PRang:
        if (now >= a.due) { a.lot = LRing; a.phase = PRing; a.due = now + 10 + 20 * r; q->rang = true; }
        m = {uint8_t(ActPhone), uint8_t(MannerNervous), LookAhead, kNoWhere, float((std::max)(.2, a.due - now)), 0};
        if (a.place >= 0 && g.world.net->places[size_t(a.place)].kind != traffic::Phone) { m.act = kActInside; m.at = kPlaceAt | a.place; }
        return true;
    case PLeave:
        if (d < a.keep && !w.arrived && now - a.since < 30) { m = away(a, *q, a.keep); return true; }
        a.phase = PGone;
        return false;
    default:                                                // his day goes on; round it
        if (!w.barred || !lies(*q) || person(a.who).age < 18) return false;
        a.lot = LPass;                                      // no way through: he stands with the others for a while
        a.phase = PRing;
        a.since = now;
        a.due = now + 5 + 12 * share(a.who, uint32_t(now));
        m = stands_there(i, *q, a.due);
        return true;
    }
}
// Nobody tells a joke beside it: while he is near, whatever he is doing, none of the ordinary cards.
bool hushed(int i) {
    const Alarm* q = alarm_near(px[size_t(i)], pz[size_t(i)], 30);
    return q && (lies(*q) || g.now.seconds - q->last < 40);
}
void alarm_step(const Now& n) {
    bool any_ = false;
    for (Alarm& q : alarm_) {
        if (!q.deed) continue;
        if (n.seconds > q.ends || n.seconds < q.at) { q = Alarm(); continue; }
        any_ = any_ || lies(q);
        if (!q.cast) cast(q);
    }
    if (!any_) return;
    // Those who come along: half a second until everybody has been asked whether he sees it.
    for (int i = int(tick % 15); i < outside_; i += 15) {
        Slot& a = slot[size_t(i)];
        if (a.who == ~0u || (a.al && alarm_of(a.al)) || on_duty(a.who)) continue;
        Alarm* q = alarm_near(px[size_t(i)], pz[size_t(i)], kFind);
        if (!q) q = alarm_near(px[size_t(i)], pz[size_t(i)], 32);
        if (!q || !lies(*q) || q->at > n.seconds - .8) continue;
        const auto& w = body(i);
        if (w.doing == walkers::Run || w.doing == walkers::Board) continue;
        const bool sees = g.world.net->sees(w.now.x, w.now.z, q->x, q->z);
        if (sees && !minds::covered(q->dead)) fight::feels(a.who,q->alive ? fight::WoundSeen : fight::BodySeen,1.f-metres(w.now.x,w.now.z,q->x,q->z)*.032f,q->x,q->z); // FEEL
        if (n.seconds - q->at < 9) {                        // he had his back to it, but now everybody turns round
            if (a.play >= 0) end_play(a.play);
            a.al = q->deed; a.lot = LNone; a.phase = PStart; a.saw = sees; a.haste = 0; // FEEL
            a.due = n.seconds + .4 + 2.2 * share(a.who, q->deed ^ 0x83);
            q->cast = false;
            if (sees) sees_late(a.who, q->deed);
            call_[size_t(i)] = 1;
            continue;
        }
        if (!sees || metres(px[size_t(i)], pz[size_t(i)], q->x, q->z) > kFind) continue;
        const Person p = person(a.who);
        const float r = share(a.who, q->deed ^ 0x81), d = metres(w.now.x, w.now.z, q->x, q->z);
        if (a.play >= 0) end_play(a.play);
        a.al = q->deed;
        a.phase = PStart;
        a.saw = true;
        a.haste = 0;
        a.due = n.seconds + .2 + .5 * r;
        a.lot = with_child(i) ? LChild : r < (n.seconds - q->at < 60 ? .42f : .2f) + .002f * (50 - float(p.cou)) || d < 5 ? LPass : LOff;
        a.keep = a.lot == LChild ? 26.f : a.lot == LPass ? 9 + 6 * share(a.who, q->deed ^ 0x82) : 0.f;       // the others go on, and look at it as they go
        if (a.lot == LOff) a.phase = PGone;
        sees_late(a.who, q->deed);
        call_[size_t(i)] = 1;
    }
}
