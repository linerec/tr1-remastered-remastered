// Whoever is in the room she is in is a slot of the minds, like anybody on foot (city_walkers.h, Indoor): what goes on in him and what
// he does about it comes from city_mind.h, and here it becomes something one can do on that seat, behind that counter, in that queue.
// Part of city_rooms.cpp, control thread; under its lock.
constexpr int kIndoor = 64;                         // a room has held 29
walkers::Indoor indoor_[kIndoor];
int minds_room = -1;                                // whose they are

int slot_in_mind(const Guest& e) { return e.slot < 0 || !minds::ready() ? -1 : minds::first_indoor() + e.slot; }
bool at_board(const Room& r, const Seat& s) { return s.role == Bar || (s.role == Table && r.plan->kind != Home); }     // something before him to lay his hands on

// The mind knows that he sits, not on what.
uint8_t fitted(const Room& r, const Guest& e, uint8_t a) {
    if (e.phase == Beside || e.seat < 0) return a;
    const Seat& s = seat(r, e.seat);
    if (!seated(uint8_t(s.act))) return a;
    if (s.role == Table && r.plan->kind == Shop) return a == ActChairNervous ? a : uint8_t(ActChairStill);         // under the barber's cape
    const bool board = at_board(r, s), eats = r.plan->kind == Cafe || r.plan->kind == Pub;
    switch (a) {
    case ActTableDrink: return board && has_glass(r, e) ? a : uint8_t(board ? ActTable : ActChair);
    case ActTableEat: return board && eats && s.role == Table ? a : uint8_t(board ? ActTable : ActChair);
    case ActCower: case ActFrozen: case ActAghast: a = ActChairNervous; break;
    default: break;
    }
    if (!seated(a)) a = ActChairHear;
    static const uint8_t pair[][2] = {{ActChair, ActTable}, {ActChairTalk, ActTableTalk}, {ActChairHear, ActTableHear}, {ActChairThink, ActTableThink}, {ActChairNervous, ActTableNervous}, {ActChairYawn, ActTableYawn}};
    for (const auto& q : pair) { if (board && a == q[0]) return q[1]; if (!board && a == q[1]) return q[0]; }
    return a;
}
// Out of the door, now, and he does not come in again by the next line of the same errand.
void goes(Room& r, Guest& e, bool fast) {
    const uint32_t c = e.lead >= 0 ? uint32_t(e.lead) : e.id;
    const float hour = g.scene.hour < 4 ? g.scene.hour + 24 : g.scene.hour;
    for (Visit& v : r.visits) if (v.citizen == c && !v.staff && hour >= v.from && hour < v.until) v.until = hour;
    for (Guest& o : r.guests) if (o.id == c || (o.lead >= 0 && uint32_t(o.lead) == c)) { if (fast) { o.gait = ActHurry; } o.led = false; leave(r, o); }
}
// Up to somebody else in the room, or to her; his seat is kept for him.
bool goes_up_to(Room& r, Guest& e, int32_t at) {
    float x = 0, z = 0;
    if (!minds::where_is(at, x, z) || hushed(r)) return false;
    const V3 to = inside(*r.house, x, r.house->o[1], z);
    V3 from = e.p;
    if (e.phase == Settled && e.seat >= 0) {
        const Seat& s = seat(r, e.seat);
        if (seated(uint8_t(s.act)) && !before_seat(r, s, from)) return false;                       // he sits in the corner of a settle
        if (s.role == Bar && seated(uint8_t(s.act))) return false;
    }
    from.y = e.p.y;
    const float dx = from.x - to.x, dz = from.z - to.z, d = std::hypot(dx, dz);
    if (d < 1.1f) { e.arrived = true; return false; }
    e.path = path(r, from, {to.x + dx / d * .85f, from.y, to.z + dz / d * .85f});
    e.beside = true;
    e.arrived = false;
    if (e.phase == Settled && e.seat >= 0 && seated(uint8_t(seat(r, e.seat).act))) { e.front = from; e.phase = Rising; e.act = e.before = ActStandUp; e.since = 0; }
    else e.phase = Walking;
    return true;
}
void back_to_seat(Room& r, Guest& e) {
    const int k = e.seat;
    e.beside = e.arrived = false;
    if (k < 0) { leave(r, e); return; }
    e.seat = -1;                                    // to_seat gives it back to him
    to_seat(r, e, k);
}
// Asked when he is due, or when something calls for it. True: the mind has him, and the room lets him be.
bool minded(Room& r, Guest& e) {
    const int n = slot_in_mind(e);
    if (n < 0 || n >= minds::bodies()) { e.led = false; return false; }
    e.ask -= kTick;
    if (e.ask > 0 && !minds::called()[n]) return e.led;
    if (hushed(r) && !minds::performing(e.id)) { e.ask = .5f; e.led = false; return false; }          // the story has the room
    const minds::Move m = minds::move(n, g.scene.minute);
    e.ask = (std::max)(.12f, m.seconds);
    e.does = m;
    if (m.at == minds::kBackAt) {                   // the way he came: out
        e.does.act = minds::kActNone;
        if (e.staff || e.lodger || r.plan->kind == Home) { e.led = false; return false; }
        goes(r, e, m.haste || m.manner == MannerBrisk);
        return true;
    }
    if (m.act == ActWalk || m.act == ActFlee || m.act == ActHurry) {
        e.does.act = minds::kActNone;
        if (e.staff && r.plan->kind != Home && r.plan->kind != Library) return e.led = false;                        // he does not leave his counter for it
        return e.led = goes_up_to(r, e, m.at);
    }
    if (m.act < kActs) {
        act(e, fitted(r, e, m.act));
        e.led = true;
        e.stay = (std::max)(e.stay, m.seconds + .5f);
        return true;
    }
    e.does.act = minds::kActNone;
    if (e.led && e.phase == Settled) act(e, manner_of(r, e));
    return e.led = false;
}
// Which way he turns while he does it: to the one he speaks with, if he stands.
float faces(const Room& r, const Guest& e, float yaw) {
    if (!e.led || e.does.at < 0 || e.does.look != minds::LookAt) return e.led && e.does.look == minds::LookLara ? std::atan2(g.lara.x - e.p.x, g.lara.z - e.p.z) : yaw;
    float x = 0, z = 0;
    if (!minds::where_is(e.does.at, x, z)) return yaw;
    const V3 to = inside(*r.house, x, r.house->o[1], z);
    return std::hypot(to.x - e.p.x, to.z - e.p.z) < .25f ? yaw : std::atan2(to.x - e.p.x, to.z - e.p.z);
}
// How somebody spends his time there, by what shows of him: 0 as ever.
uint8_t mood_of(const Guest& e) {
    const int n = slot_in_mind(e);
    const minds::State* const s = n >= 0 && n < minds::bodies() ? minds::seen(n) : nullptr;
    return s && s->sign >= minds::kSign ? s->seems : uint8_t(minds::Even);
}
// What one feels for the other, -1..1; 0 for strangers. Friends sit down together, and whoever cannot stand somebody sits elsewhere.
float likes(uint32_t a, uint32_t b) {
    const citizens::Citizens* const book = life_book();
    if (!book || a >= uint32_t(book->citizens()) || b >= uint32_t(book->citizens())) return 0;
    int n = 0;
    book->between(a, b, n);
    if (!n) return 0;
    const auto s = book->stance(a, b, citizens::day_of_year(int(std::floor(minds::clock() / 1440))));
    return (std::max)(-1.f, (std::min)(1.f, float(s.g[citizens::GWarmth] - s.g[citizens::GWariness] / 2) / 60));
}
// After everybody's step: what the minds may know of them.
void show_minds(const walkers::Walkers& folk) {
    if (minds_room != g.here) {
        if (minds_room >= 0) for (Guest& e : g.room[size_t(minds_room)].guests) { e.slot = -1; e.led = false; e.does = {}; }
        for (walkers::Indoor& q : indoor_) q = walkers::Indoor();
        minds_room = g.here;
        if (g.here >= 0) for (Guest& e : g.room[size_t(g.here)].guests) e.been = 1e3f;       // whoever sits there when she comes in has sat there for a while
    }
    if (g.here < 0) return;
    Room& r = g.room[size_t(g.here)];
    bool used[kIndoor] = {};
    for (Guest& e : r.guests) if (e.slot >= 0 && indoor_[e.slot].w.id == e.id && indoor_[e.slot].w.doing != walkers::Away) used[e.slot] = true; else e.slot = -1;
    for (Guest& e : r.guests) {
        if (e.lodger || e.slot >= 0) continue;
        for (int k = 0; k < kIndoor && e.slot < 0; ++k) if (!used[k] && indoor_[k].w.doing == walkers::Away) { used[k] = true; e.slot = int16_t(k); indoor_[k] = walkers::Indoor(); }
    }
    for (int k = 0; k < kIndoor; ++k) if (!used[k]) indoor_[k] = walkers::Indoor();
    for (Guest& e : r.guests) {
        if (e.slot < 0) continue;
        walkers::Indoor& q = indoor_[e.slot];
        walkers::Walker& w = q.w;
        const V3 a = outside(*r.house, {e.was.x, e.was.y + e.whigh, e.was.z}), b = outside(*r.house, {e.p.x, e.p.y + e.high, e.p.z});
        w = e.self;
        w.id = e.id;
        w.was = {a.x, a.y, a.z, street_yaw(*r.house, e.wyaw)};
        w.now = {b.x, b.y, b.z, street_yaw(*r.house, e.yaw)};
        w.speed = std::hypot(b.x - a.x, b.z - a.z) * 30;
        w.extra = uint8_t(w.extra & ~(walkers::Umbrella | walkers::Bag));
        w.place = int16_t(r.house->place);
        w.with = -1;
        if (e.lead >= 0) for (const Guest& o : r.guests) if (int(o.id) == e.lead && o.slot >= 0) w.with = int16_t(folk.size() + o.slot);
        const bool sits = e.phase == Settled && e.seat >= 0 && seated(uint8_t(seat(r, e.seat).act));
        w.doing = uint8_t(sits ? walkers::Sit : e.phase == Settled || e.phase == Beside || e.phase == Rising ? walkers::Stand : walkers::Walk);
        w.act = e.led ? e.does.act : minds::kActNone;
        w.as = minds::kActNone;
        w.manner = e.does.manner; w.eyes = e.does.look; w.at = e.does.at; w.card = e.does.card;
        w.arrived = e.arrived;
        q.room = int16_t(g.here);
        q.been = e.been;
        const uint32_t role = e.seat >= 0 ? seat(r, e.seat).role : uint32_t(Stand);
        q.within = uint8_t(e.phase == Beside ? walkers::StandsThere : e.phase != Settled ? walkers::Afoot : e.staff ? walkers::AtCounter : sits ? walkers::AtTable :
                           role == Browse ? walkers::AtShelf : role == Queue ? walkers::InLine : walkers::StandsThere);
    }
}
// His face and where he looks; his act is the room's own business.
void dress_guest(const Guest& e, PersonState& s) {
    const int n = slot_in_mind(e);
    if (n < 0 || n >= minds::bodies() || indoor_[e.slot].w.id != e.id) return;
    walkers::Walker w = indoor_[e.slot].w;
    PersonState o = {};
    w.act = minds::kActNone;
    mindplay::dress(n, w, Act(e.act), o);
    s.manner = o.manner; s.mien = o.mien; s.felt = o.felt; s.bears = o.bears; s.signs = o.signs;
    s.flags |= uint8_t(o.flags & (PersonLooks | PersonSpeaks));
    for (int k = 0; k < 3; ++k) s.look[k] = o.look[k];
}
