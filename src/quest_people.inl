// The people of Kingsmere in the stories (docs/QUESTS.md, "Townspeople"): somebody out of the town's book, or a stranger, whom
// the city draws and the quest file moves. He stands where an [occasion] puts him, goes where she goes, sits beside her in a
// car, or shows her the way. Inside quest.cpp, simulation thread only; errand_play.h reckons the steps.
// occasions.inl: she is talking to him; nobody sees that place; he has no part in an occasion for the present
namespace guests { bool busy(size_t k); bool here(size_t k); bool unseen(double x, double y, double z); void forget(size_t k); }
namespace folk {
using errand::P3;
struct Player {
    enum Mode { Off, Cast, Behind, Leads } mode = Off;
    bool known = false;                     // looked for in the book
    uint32_t citizen = ~0u;                 // his number there; ~0u: a stranger
    unsigned look = 0;
    errand::Pace pace;
    float x = 0, y = 0, z = 0, yaw = 0, walked = 0;         // level, y down
    bool rides = false, hidden = false, moved = false;      // moved: he no longer stands where he was put
    const ActWord* rest = nullptr;          // what he is at when nobody speaks to him
    const ActWord* word = nullptr;          // how he says what he says just now
    int from = 0, until = 0, still = 0;
    int walk = -1;                          // the [walk] he leads
    int stop = 0, waited = 0;               // of his round (`route`)
    bool walks = false;
    errand::Companion mate;
    errand::Guide guide;
    uint8_t act = 0, before = 0;
    float since = 9;
    city::PersonState was{}, is{};
    bool fresh = true;                      // nothing to come from: no sliding in from where he was
};
std::vector<Player> cast;                   // parallel to g_script.npcs
errand::Trail trail;
int now = 0;
bool rode = false;

bool here(size_t k) { return k < cast.size() && cast[k].mode != Player::Off; }
bool is_townsman(size_t k) { return k < g_script.npcs.size() && g_script.npcs[k].townsman(); }
// Where somebody of a story is: on the story's stage, or wherever his own day has him; the others are items.
bool pose(size_t k, street::Pose& p) {
    if (k >= g_script.npcs.size()) return false;
    if (!is_townsman(k)) {
        if (k >= g_npc.size() || g_npc[k].item < 0) return false;
        p = street_pose(item_at(g_npc[k].item));
        return true;
    }
    if (here(k)) { p = {cast[k].x, cast[k].y, cast[k].z, cast[k].yaw}; return true; }
    if (k >= cast.size() || cast[k].citizen == ~0u) return false;
    city::Chat c;
    c.citizen = cast[k].citizen;
    if (!city::life_whereabouts(c)) return false;
    p = {c.x, c.y, c.z, 0};
    if (uint8_t* const lara = tr1::lara_item()) { const auto a = street_pose(lara); p.yaw = std::atan2(a.x - c.x, a.z - c.z); }
    return true;
}
bool standing(int k) { street::Pose p; return k >= 0 && pose(size_t(k), p); }
int eyes(size_t k) {
    if (!is_townsman(k)) return g_script.npcs[k].eye;
    return k < cast.size() && cast[k].look ? int(city::people_height(cast[k].look) * errand::kMetre * .93f) : 690;
}
// The one of the script who is this citizen, -1 none.
int who_is(uint32_t citizen) {
    if (citizen != ~0u) for (size_t k = 0; k < cast.size(); ++k) if (cast[k].citizen == citizen) return int(k);
    return -1;
}
P3 to_city(float x, float y, float z) {
    double o[3]{};
    city::origin(o);
    return {float(x - o[0]), float(o[1] - y), float(z - o[2])};
}
// What carries him there: the pavement, a pier, a floor; y as near as one knows it.
float ground(float x, float y, float z, float climb = 260) {
    if (!cityphys::ready()) return y;
    const P3 c = to_city(x, y, z);
    const auto u = cityphys::under(c.x, c.y, c.z, climb, 60);
    double o[3]{};
    city::origin(o);
    const float level = float(o[1] - u.y);
    return u.kind == cityphys::NOTHING || std::fabs(level - y) > 900 ? y : level;
}
void set(Player& p, float x, float y, float z, float yaw) { p.x = x; p.y = y; p.z = z; p.yaw = yaw; }
// He comes on: where an occasion wants him.
void enter(size_t k, const Cast& c) {
    Player& p = cast[k];
    const ActWord* const rest = act_word(c.act.empty() ? "stand" : c.act);
    if (p.mode != Player::Off && !p.moved) { p.rest = rest; return; }
    const float x = float(c.x * kBlock), z = float(c.z * kBlock);
    const float y = c.has_y ? ground(x, float(c.y), z) : 2560.f - city::height(x, z);
    const uint32_t citizen = p.citizen;
    const unsigned look = p.look;
    const auto pace = p.pace;
    p = Player();
    p.known = true; p.citizen = citizen; p.look = look; p.pace = pace;
    p.mode = Player::Cast;
    p.rest = rest;
    set(p, x, y, z, float(c.yaw * kPi / 180));
    log("quest: %s is here (k%05u)", g_script.npcs[k].id.c_str(), citizen);
}
void leave(size_t k) {
    if (!here(k)) return;
    cast[k].mode = Player::Off;
    cast[k].word = nullptr;
    cast[k].moved = false;
    log("quest: %s has gone", g_script.npcs[k].id.c_str());
}
void reset() {
    cast.assign(g_script.npcs.size(), Player());
    trail.clear();
    city::life_borrow(nullptr, 0);
}
// He says something: with this in his hands and on his face, for so many ticks.
void says(size_t k, const std::string& how, int ticks) {
    if (k >= cast.size() || !is_townsman(k)) return;
    const ActWord* const w = act_word(how.empty() ? "relaxed" : how);
    cast[k].word = w;
    cast[k].from = now; cast[k].until = now + ticks;
    if (here(k) || cast[k].citizen == ~0u || !w) return;
    minds::Perform a;                       // he is about his own business: it goes through his mind
    a.act = w->talk; a.then = w->hear; a.mien = w->mien; a.felt = 190;
    a.first = ticks / 30.f; a.seconds = a.first + 5;
    minds::perform(cast[k].citizen, a);
}
void hears(size_t k) { if (k < cast.size() && cast[k].word) cast[k].until = (std::min)(cast[k].until, now); }
void known(size_t k) {
    Player& p = cast[k];
    const Npc& d = g_script.npcs[k];
    p.known = true;
    int age = d.looks.compare(0, 3, "old") == 0 ? 72 : 35;
    if (!d.called.empty()) {
        p.citizen = city::life_called(widen(d.called));
        if (p.citizen == ~0u) log("quest: nobody in Kingsmere is called %s", d.called.c_str());
        else { p.look = city::life_dress(p.citizen); age = city::life_book()->age(p.citizen); }
    }
    if (p.citizen == ~0u) p.look = city::people_look(d.looks.empty() ? "man" : d.looks.c_str(), uint32_t(d.seed));
    const auto manner = city::Manner((std::max)(0, manner_word(d.bears)));
    p.pace.walk = (std::max)(.7f, city::people_pace(p.look, city::ActWalk, manner));
    p.pace.hurry = (std::max)(p.pace.walk, city::people_pace(p.look, city::ActHurry, manner));
    p.pace.run = age < 62 && manner != city::MannerLimping && manner != city::MannerOld ? city::people_pace(p.look, city::ActRun, city::MannerPlain) : 0.f;
}
// The camera does not see that place. (guests::unseen asks for more: who appears from nowhere has to be out of earshot.)
bool offstage(const P3& p) {
    const auto* eye = reinterpret_cast<const int32_t*>(g_base + tr1::RVA_CAMERA_POS_X);
    const auto* to = reinterpret_cast<const int32_t*>(g_base + tr1::RVA_CAMERA_TARGET_X);
    const double dx = p.x - eye[0], dz = p.z - eye[2], lx = double(to[0]) - eye[0], lz = double(to[2]) - eye[2];
    const double d = std::hypot(dx, dz), l = std::hypot(lx, lz);
    return d < 1 || l < 1 || (dx * lx + dz * lz) / (d * l) < .25;
}
// Seats of a car besides the driver's, to the right of its middle and ahead of it, in metres. The wheel is on the right.
struct Place { float side, ahead; };
constexpr Place kSeats[] = {{-.37f, .02f}, {-.36f, -.86f}, {.36f, -.86f}};
int seats(const char* kind) {
    for (const char* k : {"hatch80", "hatch90", "city", "saloon", "executive", "estate", "people", "taxi", "police"}) if (std::strstr(kind, k)) return 3;
    return std::strstr(kind, "van") || std::strstr(kind, "coupe") || std::strstr(kind, "lorry") || std::strstr(kind, "ambulance") ? 1 : 0;
}
bool leads(size_t k, const World& w, int& walk) {
    for (size_t i = 0; i < g_script.walks.size(); ++i) {
        const Walk& q = g_script.walks[i];
        if (q.npc == g_script.npcs[k].id && !w.flag(q.over) && holds(q.when, w)) { walk = int(i); return true; }
    }
    return false;
}
bool talking(size_t k) { return (g_scene.on && g_scene.npc == int(k)) || guests::busy(k) || (cast[k].word && now < cast[k].until + 45); }

void move(size_t k, const World& w, const street::Pose& a, bool rides, const veh_rt::Drives& car, int& seat) {
    Player& p = cast[k];
    const Npc& d = g_script.npcs[k];
    const P3 her{a.x, a.y, a.z};
    const bool follow = !d.follows.empty() && w.flag(d.follows);
    int walk = -1;
    const bool lead = !follow && leads(k, w, walk);
    const auto had = p.mode;
    if (follow && had != Player::Behind) {
        p.mode = Player::Behind;
        p.moved = true;
        p.mate.gap = float(d.gap);
        p.rest = act_word("stand");
        if (had == Player::Off) {                   // a loaded game: he is on her heels
            if (trail.length() - trail.from() < d.gap) { p.mode = Player::Off; return; }      // when she has gone a few steps
            const P3 at = trail.at(trail.length() - float(d.gap));
            set(p, at.x, at.y, at.z, a.yaw);
            p.fresh = true;
        }
        p.mate.put({p.x, p.y, p.z}, p.yaw);
    } else if (lead && (had != Player::Leads || p.walk != walk)) {
        const auto& way = g_script.walks[size_t(walk)].way;
        if (had == Player::Off) { const float x = float(way[0] * kBlock), z = float(way[1] * kBlock); set(p, x, 2560.f - city::height(x, z), z, 0); p.fresh = true; }
        p.mode = Player::Leads;
        p.walk = walk;
        p.moved = true;
        p.rest = act_word("stand");
        p.guide.put({p.x, p.y, p.z}, p.yaw);
    } else if (!follow && !lead && d.vanishes && (had == Player::Behind || had == Player::Leads)) {
        leave(k);
    } else if (!follow && !lead && (had == Player::Behind || had == Player::Leads)) {
        p.mode = Player::Cast;                      // he stays where it ended, till nobody looks
        p.rides = p.hidden = false;
    }
    if (p.mode == Player::Off) return;
    p.hidden = false;
    if (p.mode == Player::Behind) {
        const float d2 = errand::flat({p.x, p.y, p.z}, her);
        if (rides && (p.rides || d2 < 9)) {
            if (!p.rides && cfg_testing()) log("quest: %s gets in", d.id.c_str());
            p.rides = true;
            const int n = car.kind[0] ? seats(car.kind) : 0;
            p.hidden = seat >= n;
            const Place q = kSeats[(std::min)(seat, 2)];
            ++seat;
            const float yaw = car.kind[0] ? car.yaw : a.yaw, cs = std::cos(yaw), sn = std::sin(yaw), x = car.kind[0] ? car.x : a.x, y = car.kind[0] ? car.y : a.y, z = car.kind[0] ? car.z : a.z;
            set(p, x + (cs * q.side + sn * q.ahead) * errand::kMetre, y - 45, z + (-sn * q.side + cs * q.ahead) * errand::kMetre, yaw);
            return;
        }
        if (p.rides) {                              // out on the pavement's side of it
            p.rides = false;
            const float cs = std::cos(p.yaw), sn = std::sin(p.yaw);
            const P3 mid = to_city(p.x, p.y, p.z);
            for (const float side : {-1.45f, 1.45f, -2.3f, 0.f}) {
                const float x = p.x + (cs * side - (side ? 0 : sn * 3)) * errand::kMetre, z = p.z + (-sn * side - (side ? 0 : cs * 3)) * errand::kMetre;
                const P3 c = to_city(x, p.y, z);
                const float from[3] = {mid.x, mid.y + 500, mid.z}, to[3] = {c.x, c.y + 500, c.z};
                if (side && cityphys::ready() && cityphys::ray(from, to, cityphys::SEE_FIXED & ~(1u << cityphys::PROP)).hit) continue;
                set(p, x, ground(x, p.y, z), z, p.yaw);
                break;
            }
            p.mate.put({p.x, p.y, p.z}, p.yaw);
            p.fresh = true;
        }
        p.mate.step(trail, her, p.pace);
        // What she climbed he goes round, and is there again when she is not looking.
        if ((p.mate.stuck || p.mate.behind_by(trail) > 40 || (!p.mate.joined && d2 > 30)) && now % 20 == 0 && d2 > 6 && !rides) {
            for (float back = 5; back < 40; back += 3) {
                const float s = trail.length() - back;
                if (s < trail.from()) break;
                const P3 at = trail.at(s);
                if (std::fabs(at.y - a.y) > 500 || !offstage(at) || !offstage({p.x, p.y, p.z})) continue;
                p.mate.at(trail, s, p.yaw);
                p.fresh = true;
                break;
            }
        }
        set(p, p.mate.p.x, p.mate.p.y, p.mate.p.z, p.mate.yaw);
        p.walked = p.mate.walked;
        return;
    }
    if (p.mode == Player::Cast && !p.moved && d.route.size() > 1 && !talking(k)) {      // his round
        const Waypoint& q = d.route[size_t(p.stop) % d.route.size()];
        const P3 me{p.x, p.y, p.z}, to{float(q.x * kBlock), p.y, float(q.z * kBlock)};
        const float left = errand::flat(me, to);
        if (left > .1f) {
            const float u = (std::min)(1.f, p.pace.walk * errand::kTick / left);
            p.x += (to.x - p.x) * u; p.z += (to.z - p.z) * u;
            p.y = ground(p.x, p.y, p.z);
            p.walked += (std::min)(p.pace.walk * errand::kTick, left);
            p.yaw = errand::turned(p.yaw, errand::toward(me, to), .1f);
            p.waited = 0;
            p.walks = true;
        } else {
            p.walks = false;
            if (q.has_deg) p.yaw = errand::turned(p.yaw, float(q.deg * kPi / 180), .07f);
            if (++p.waited > q.wait * 30) { p.waited = 0; ++p.stop; }
        }
        return;
    }
    p.walks = false;
    if (p.mode == Player::Leads) {
        const Walk& q = g_script.walks[size_t(p.walk)];
        std::vector<double> way = q.way;
        for (double& v : way) v *= kBlock;
        const bool hurry = q.hurry && (q.hurry_when.empty() || w.flag(q.hurry_when));
        if (!g_scene.on && !talking(k)) p.guide.step(way, her, float(q.waits), p.pace, hurry,
                                                    int(std::ceil(q.pause * 30)), float(q.facing * kPi / 180));
        else p.guide.gait = errand::Gait::Stands;
        if (p.guide.gait != errand::Gait::Stands) p.guide.p.y = ground(p.guide.p.x, p.guide.p.y, p.guide.p.z);
        set(p, p.guide.p.x, p.guide.p.y, p.guide.p.z, p.guide.yaw);
        p.walked = p.guide.walked;
        if (p.guide.there) { g_flags.insert(q.over); log("quest: %s has brought her there (%s)", d.id.c_str(), q.over.c_str()); }
    }
}
bool sits(const ActWord* w) { return w && (w->hear == city::ActSit || w->hear == city::ActChair || w->hear == city::ActSitRead); }
void dress(size_t k, const street::Pose& a) {
    Player& p = cast[k];
    const Npc& d = g_script.npcs[k];
    const float metres = errand::flat({p.x, p.y, p.z}, {a.x, a.y, a.z});
    const bool speaks = p.word && now < p.until, listens = !speaks && talking(k), seated = p.rides || (p.mode == Player::Cast && !p.moved && sits(p.rest));
    const auto gait = p.mode == Player::Behind && !p.rides ? p.mate.gait : p.mode == Player::Leads ? p.guide.gait : p.walks ? errand::Gait::Walks : errand::Gait::Stands;
    uint8_t act = p.rest ? p.rest->hear : uint8_t(city::ActStand);
    if (gait != errand::Gait::Stands) { act = gait == errand::Gait::Runs ? city::ActRun : gait == errand::Gait::Hurries ? city::ActHurry : city::ActWalk; p.still = 0; }
    else if (p.rides) act = speaks ? city::ActSitTalk : city::ActSit;
    else if (seated) act = speaks ? p.rest->talk : listens && p.rest->hear == city::ActSitRead ? uint8_t(city::ActSit) : p.rest->hear;
    else if (speaks) {
        act = p.word->talk;
        const float once = city::people_lasts(p.look, city::Act(act));
        if (once > 0 && (now - p.from) / 30.f > once) act = p.word->talk == city::ActNo || p.word->talk == city::ActAghast ? city::ActTalkNervous : city::ActTalkRelaxed;
    } else if (listens) act = p.word ? p.word->hear : uint8_t(city::ActHearRelaxed);
    else if (p.moved && ++p.still > 200) act = city::ActWait;
    const bool standing_ = gait == errand::Gait::Stands && !seated;
    if ((speaks || listens) && standing_) p.yaw = errand::turned(p.yaw, errand::toward({p.x, p.y, p.z}, {a.x, a.y, a.z}), .09f);
    if (p.mode == Player::Behind) p.mate.yaw = p.yaw;
    if (p.mode == Player::Leads) p.guide.yaw = p.yaw;
    if (act != p.act) { p.before = p.act; p.act = act; p.since = 0; } else p.since += 1 / 30.f;
    city::PersonState s{};
    const P3 c = to_city(p.x, p.y, p.z);
    s.p[0] = c.x; s.p[1] = c.y; s.p[2] = c.z;
    s.yaw = p.yaw; s.walked = p.walked; s.since = p.since; s.act = act;
    s.manner = uint8_t((std::max)(0, manner_word(d.bears)));
    if (speaks) s.flags |= city::PersonSpeaks;
    if ((speaks || listens || (metres < d.look * 2.36f && standing_ && metres < 5)) && metres < 14) {
        const P3 eye = to_city(a.x, a.y - kLaraEye, a.z);
        s.flags |= city::PersonLooks;
        s.look[0] = eye.x; s.look[1] = eye.y; s.look[2] = eye.z;
    }
    if (p.word && now < p.until + 90) { s.mien = p.word->mien; s.felt = 200; }
    p.was = p.fresh ? s : p.is;
    if (p.fresh) { p.before = act; p.since = s.since = p.was.since = 9; }
    p.is = s;
    p.fresh = false;
}
void lay(std::vector<city::Person>& out) {
    for (const auto& p : cast) {
        if (p.mode == Player::Off || p.hidden || p.fresh || out.size() >= city::kPeople) continue;
        city::Person q{};
        q.was = p.was; q.now = p.is; q.before = p.before; q.before_manner = p.is.manner; q.look = uint16_t(p.look);
        out.push_back(q);
    }
}
void tick(uint8_t* lara) {
    ++now;
    if (cast.size() != g_script.npcs.size()) reset();
    bool any = false;
    for (const auto& p : cast) any |= p.mode != Player::Off;
    if (g_sess.level != 0 || !story::state().inHome || !city::ready() || !city::life_book()) {
        if (any) reset();
        return;
    }
    city::life_also(&lay);
    const auto a = street_pose(lara);
    veh_rt::Drives car;
    const bool drives = veh_rt::drives(car), rides = drives || bike_riding();
    if (rides) { if (!rode) trail.clear(); }
    else if (!(at<uint16_t>(lara, tr1::ITEM_FLAGS) & tr1::ITEM_AIRBORNE) && at<int16_t>(tr1::lara_info(), tr1::INFO_WATER_STATUS) == 0) trail.add({a.x, a.y, a.z});
    rode = rides;
    const GameWorld w;
    int seat = 0;
    uint32_t away[24];
    int n = 0;
    for (size_t k = 0; k < cast.size(); ++k) {
        if (!is_townsman(k)) continue;
        if (!cast[k].known) known(k);
        // Where a story has left him he stands until nobody looks; then he is where he belongs.
        if (cast[k].mode == Player::Cast && (cast[k].moved || !guests::here(k)) && now % 30 == int(k) % 30 && !talking(k) && guests::unseen(cast[k].x, cast[k].y, cast[k].z)) {
            leave(k);
            guests::forget(k);
        }
        move(k, w, a, rides, car, seat);
        if (cast[k].mode == Player::Off) { if (cast[k].word && now > cast[k].until + 120) cast[k].word = nullptr; continue; }
        dress(k, a);
        if (cast[k].citizen != ~0u && n < 24) away[n++] = cast[k].citizen;
    }
    city::life_borrow(away, n);
}
// Lara and they do not walk through each other. Who goes with her steps aside by himself.
void push(uint8_t* lara) {
    const auto a = street_pose(lara);
    for (size_t k = 0; k < cast.size(); ++k) {
        const Player& p = cast[k];
        if (p.mode == Player::Off || p.mode == Player::Behind || p.hidden || std::fabs(p.y - a.y) > 700) continue;
        const float dx = a.x - p.x, dz = a.z - p.z, d = std::hypot(dx, dz), r = 210;
        if (d >= r || d < 1) continue;
        const int x = int(p.x + dx * r / d), z = int(p.z + dz * r / d);
        int16_t room = at<int16_t>(lara, tr1::ITEM_ROOM);
        const int h = floor_at(x, int(a.y) - 256, z, &room);
        if (h == tr1::NO_HEIGHT) continue;
        at<int32_t>(lara, tr1::ITEM_POS_X) = x;
        at<int32_t>(lara, tr1::ITEM_POS_Z) = z;
    }
}
void inspect() {
    for (size_t k = 0; k < cast.size(); ++k) if (cast[k].mode != Player::Off) {
        const auto& p = cast[k];
        log("quest: %s k%05u mode %d at %.2f %.0f %.2f act %d gait %d rides %d hidden %d", g_script.npcs[k].id.c_str(), p.citizen, int(p.mode), p.x / kBlock, p.y, p.z / kBlock, int(p.act),
            int(p.mode == Player::Behind ? p.mate.gait : p.guide.gait), int(p.rides), int(p.hidden));
    }
}
} // namespace folk
