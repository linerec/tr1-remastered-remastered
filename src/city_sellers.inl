// Whoever sells in the square is somebody of the book (Citizens::pitch), stands behind his boards when city_market_plan.h says that
// he trades, and has the minds, the voice and the memory of anybody else. Part of city_life.cpp, control thread. Further off than
// kSells the market draws them by itself, by their own faces (life_face).
constexpr int kSellers = 48;
constexpr float kSells = 45 * 434.f;
struct Seller {
    uint32_t id = ~0u;
    market::Stand s;
    minds::Move does = {minds::kActNone, 0, minds::LookAhead, minds::kNoWhere, 0, 0};
    float ask = 0, since = 9, yaw = 0, hears = 0;
    uint8_t act = ActStand, before = ActStand, manner_was = 0;
    int beat = -1;
    bool led = false, there = false;
    PersonState was = {};
} seller_[kSellers];
constexpr int kInRooms = 64;                        // city_rooms_minds.inl, kIndoor
walkers::Indoor within_[kInRooms + kSellers];

// Those in the room she is in, and after them those behind the stalls: one list for the minds (World::indoors).
const walkers::Indoor* everybody_within(int& n) {
    int m = 0;
    const walkers::Indoor* const in = rooms_indoors(m);
    for (int i = 0; i < kInRooms; ++i) within_[i] = i < m ? in[i] : walkers::Indoor();
    n = kInRooms + kSellers;
    return within_;
}
int seller_slot(int k) { return minds::first_indoor() + kInRooms + k; }
void sellers_step(const walkers::Scene& w, bool dark) {
    if (!t.book.ready()) return;
    static market::Stand now[kSellers];
    const int n = market::stands(now, kSellers, w.px, w.pz, kSells);
    for (Seller& q : seller_) q.there = false;
    for (int i = 0; i < n; ++i) {
        const int c = t.book.pitch(now[i].pitch, now[i].which);
        // FEEL: hand the seller to the walkers at his own pitch. No replacement behind the counter.
        if (c >= 0 && fight::fleeing(uint32_t(c))) {
            if (t.folk.slot_of(c)<0 && t.folk.set_down(c,now[i].p[0],now[i].p[2],now[i].yaw)>=0) t.folk.release(c);
            market::kept(now[i].pitch,now[i].which,true);
            continue;
        }
        market::kept(now[i].pitch,now[i].which,false);
        if (c < 0 || minds::gone(uint32_t(c)) || life_borrowed(uint32_t(c)) || t.folk.slot_of(uint32_t(c)) >= 0) continue;       // he is still on his way: the market has somebody there meanwhile
        int k = -1;
        for (int j = 0; j < kSellers; ++j) if (seller_[j].id == uint32_t(c)) k = j;
        for (int j = 0; j < kSellers && k < 0; ++j) if (seller_[j].id == ~0u) { k = j; seller_[j] = Seller(); seller_[j].id = uint32_t(c); seller_[j].yaw = now[i].yaw; }
        if (k < 0) continue;
        seller_[k].s = now[i];
        seller_[k].there = true;
        market::kept(now[i].pitch, now[i].which, true);
    }
    for (int k = 0; k < kSellers; ++k) {
        Seller& q = seller_[k];
        walkers::Indoor& slot = within_[kInRooms + k];
        if (q.id == ~0u) { slot = walkers::Indoor(); continue; }
        if (!q.there) { market::kept(q.s.pitch, q.s.which, fight::fleeing(q.id)); q = Seller(); slot = walkers::Indoor(); continue; }
        // ---- what he is at: what the hour asks for, unless something is on his mind
        const uint32_t dice = q.id * 2654435761u;
        q.since += 1 / 30.f;
        q.hears = (std::max)(0.f, q.hears - 1 / 30.f);
        const int me = seller_slot(k);
        const bool minded = minds::ready() && me < minds::bodies() && minds::slot_of(q.id) == me;
        const auto does = [&](uint8_t a) { if (a != q.act) { q.before = q.act; q.act = a; q.since = 0; } };
        q.ask -= 1 / 30.f;
        if (minded && (q.ask <= 0 || minds::called()[me])) {
            const minds::Move m = minds::move(me, w.minute);
            q.does = m;
            q.ask = (std::max)(.12f, m.seconds);
            q.led = m.act < kActs && m.act != ActWalk && m.act != ActHurry && m.act != ActFlee;          // he leaves his boards to nobody
            if (q.led) does(m.act);
        }
        const int beat = int((minds::seconds() + double(dice % 97)) / (9. + (dice >> 8) % 9));
        if (!q.led && (beat != q.beat || (people_lasts(life_face(q.id), Act(q.act)) > 0 && q.since > people_lasts(life_face(q.id), Act(q.act))))) {
            static const uint8_t busy[] = {ActServe, ActCounter, ActTalkRelaxed, ActServe, ActCounter, ActStand, ActReach, ActCounter}, slow[] = {ActStand, ActWait, ActDrink, ActCounter, ActStand, ActLookRound, ActWait, ActRead}, early[] = {ActStoop, ActHandsOn, ActHigh, ActCounter};
            const uint32_t r = (dice ^ uint32_t(beat) * 40503u) * 2246822519u >> 13;
            does(q.s.now.halfway ? uint8_t(ActHigh) : q.s.now.sight < market::Open ? early[r % 4] : q.s.now.sight == market::Late ? slow[r % 8] : busy[r % 8]);
        }
        q.beat = beat;
        if (!q.led && q.hears > 0) does(ActTalkRelaxed);
        // ---- where he looks and stands
        float want = q.s.yaw, x = 0, z = 0;
        const bool her = q.hears > 0 || (q.led && q.does.look == minds::LookLara);
        if (her) want = std::atan2(w.px - q.s.p[0], w.pz - q.s.p[2]);
        else if (q.led && q.does.look == minds::LookAt && minds::where_is(q.does.at, x, z)) want = std::atan2(x - q.s.p[0], z - q.s.p[2]);
        want = q.s.yaw + (std::max)(-1.2f, (std::min)(1.2f, std::remainder(want - q.s.yaw, 6.2831853f)));      // over the boards, not with his back to them
        q.yaw += std::remainder(want - q.yaw, 6.2831853f) * .14f;
        walkers::Walker& b = slot.w;
        b = t.folk.guise(q.id, walkers::ToWork);
        b.id = q.id;
        b.was = b.now = {q.s.p[0], q.s.p[1], q.s.p[2], q.yaw};
        b.extra = uint8_t(b.extra & ~(walkers::Umbrella | walkers::Bag));
        b.doing = walkers::Stand;
        b.purpose = walkers::ToWork;
        b.with = -1;
        b.act = q.led ? q.does.act : minds::kActNone;
        b.as = minds::kActNone;
        b.manner = q.does.manner; b.eyes = q.does.look; b.at = q.does.at; b.card = q.does.card;
        walkers::Line line;
        b.place = int16_t(now_at(q.id, line) >= 0 ? line.place : 0);
        slot.room = -1;                             // under the sky: he sees the street, and the street sees him
        slot.within = walkers::AtCounter;
        slot.been = 1e3f;
        // ---- his picture
        Person o = {};
        PersonState s = {};
        walkers::Walker plain = b;
        plain.act = minds::kActNone;
        if (minded) mindplay::dress(me, plain, Act(q.act), s);
        s.act = q.act;
        for (int j = 0; j < 3; ++j) s.p[j] = q.s.p[j];
        s.yaw = q.yaw; s.since = q.since; s.walked = 0;
        s.flags = uint8_t(s.flags | (q.act == ActDrink ? PersonMug : 0));
        if (dark && !s.manner) s.manner = MannerPlain;
        o.now = s;
        o.was = q.was.p[0] == s.p[0] && q.was.p[2] == s.p[2] ? q.was : s;
        o.was.act = s.act; o.was.manner = s.manner;
        q.was = s;
        o.before = q.before;
        o.before_manner = s.manner;
        o.look = uint16_t(life_face(q.id)); o.wears = people_wears(o.look, q.id);
        if (made.folk.size() < kPeople) made.folk.push_back(o);
    }
}
void sellers_shut() { for (Seller& q : seller_) { if (q.id != ~0u) market::kept(q.s.pitch, q.s.which, false); q = Seller(); } for (auto& q : within_) q = walkers::Indoor(); }
const Seller* seller(uint32_t citizen) { for (const Seller& q : seller_) if (q.id == citizen && q.there) return &q; return nullptr; }
bool behind_a_stall(Chat& who) {                    // if he sells there now: where he is
    const Seller* const q = seller(who.citizen);
    if (!q) return false;
    who.x = q->s.p[0] + kX0; who.y = kY0 - q->s.p[1]; who.z = q->s.p[2] + kZ0;
    walkers::Line line;
    who.place = now_at(who.citizen, line) >= 0 ? line.place : -1;
    clock(who);
    return true;
}
