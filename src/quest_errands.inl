// What the stories of Kingsmere need besides their people (docs/QUESTS.md, "Stories"): lines that go by while she keeps the
// reins, the telephone in her study, vehicles and small things put in place, and what may go wrong while it lasts. Inside
// quest.cpp, simulation thread only; the things alone are handed to the render thread, under a lock.

// Lines under the picture. They need nobody's leave: she walks, climbs or drives on. What they do is done when they are over.
namespace captions {
struct State {
    int talk = -1, line = 0, from = 0, until = 0, rest = 0;
    unsigned serial = 0;
    bool sound = false;
    std::wstring shown;
};
State s;
int now = 0;
bool on() { return s.talk >= 0; }
bool ko() { return !_wcsicmp(g_lang, L"ko"); }
void wipe() {
    if (!s.shown.empty() && !wcscmp(g_ui.ambient, s.shown.c_str())) { g_ui.ambient[0] = g_ui.resident[0] = 0; ui_dirty(); }
    s.shown.clear();
}
void stop(int rest) {
    if (on() && s.sound) sound::stop(g_script.talks[s.talk].dub[s.line].c_str());
    if (on()) spoken::stop(200);
    wipe();
    s = State();
    s.rest = now + rest;
}
void line() {
    const Talk& t = g_script.talks[s.talk];
    const Line& l = t.lines[s.line];
    const std::wstring who = speaker_name(l.speaker);
    set_wstr(g_ui.resident, 48, who);
    set_wstr(g_ui.ambient, 192, l.text);
    s.shown = g_ui.ambient;
    s.from = now;
    s.until = now + errand::reading(l.text.size(), ko());
    s.serial = 0;
    s.sound = t.dub.size() == t.lines.size() && t.dub[s.line] != "-" && sound::play(t.dub[s.line].c_str());
    if (!s.sound) {
        spoken::say(t, size_t(s.line));
        if (const int ms = spoken::line ? spoken::length(l) : 0) s.until = now + (std::max)(ms * 30 / 1000 + 12, errand::reading(l.text.size(), ko()) * 2 / 3);
    }
    spoken::ready(t, s.line + 1);
    ui_dirty();
    for (size_t k = 0; k < g_script.npcs.size(); ++k)
        if (g_script.npcs[k].id == l.speaker) folk::says(k, l.gesture, s.until - now - 12);
}
void begin(int ti) {
    if (on() || now < s.rest || g_scene.on || g_run.on || g_ui.town.mode) return;
    const Talk& t = g_script.talks[ti];
    if (cfg_testing()) log("quest: words %s (%s, %zu lines)", t.id.c_str(), t.file.c_str(), t.lines.size());
    s = State();
    s.talk = ti;
    if (t.lines.empty()) { g_seen.insert(t.id); s.talk = -1; runner_start(ti, 0); return; }
    line();
    if (t.at_once) { g_seen.insert(t.id); runner_start(ti, 0); }
}
// The two who speak have to be near: metres to the nearer of them.
float away(const Talk& t, uint8_t* lara) {
    const auto a = street_pose(lara);
    float best = 1e9f;
    for (const Line& l : t.lines) {
        const int k = g_script.npc_index(l.speaker);
        street::Pose p;
        if (k >= 0 && folk::pose(size_t(k), p) && std::fabs(p.y - a.y) < 1300) best = (std::min)(best, std::hypot(p.x - a.x, p.z - a.z) / errand::kMetre);
    }
    return best;
}
// What two say in passing needs both of them: metres to the one of the house who speaks in it, none if nobody does.
float speaker_off(const Talk& t, uint8_t* lara) {
    const auto a = street_pose(lara);
    float far_ = -1;
    for (const Line& l : t.lines) {
        const int k = g_script.npc_index(l.speaker);
        if (k < 0 || size_t(k) >= g_npc.size() || g_npc[size_t(k)].item < 0) continue;
        const auto p = street_pose(item_at(g_npc[size_t(k)].item));
        far_ = (std::max)(far_, std::hypot(p.x - a.x, p.z - a.z) / errand::kMetre);
    }
    return far_;
}
void tick(uint8_t* lara, int level, const World& w) {
    ++now;
    spoken::tick();
    // The stories told in passing are all of the open air. Under the ground, and when she has been set down somewhere else, they
    // are broken off; they were not heard to the end, so they come again when she is back.
    const auto stands = street_pose(lara);
    static float ox = 0, oz = 0;
    const bool leapt = std::hypot(stands.x - ox, stands.z - oz) > 20 * errand::kMetre;
    ox = stands.x; oz = stands.z;
    const bool below = level == 0 && (city::rooms_below() || city::wild::here());
    if (leapt) camera_look_cancel();
    if (leapt || below) {
        if (on() && !g_script.talks[s.talk].at_once) stop(60);
        s.rest = (std::max)(s.rest, now + 60);
        if (!on()) return;
    }
    if (on()) {
        const Talk& t = g_script.talks[s.talk];
        if (g_scene.on || (g_run.on && !t.at_once) || at<int16_t>(lara, tr1::ITEM_HITPOINTS) <= 0) { stop(45); return; }
        if (t.on == Trigger::kHear && away(t, lara) > float(t.ear) + 4.5f) { stop(90); return; }          // she has gone on; she can come back and hear it again
        if (t.actions.empty() && speaker_off(t, lara) > 24) { stop(90); return; }
        if (s.sound) {
            const int ms = sound::cursor(t.dub[s.line].c_str(), s.serial);
            if (ms >= 0 && now - s.from < 30 * 30) s.until = (std::max)(s.until, now + 8);
        }
        if (g_ui.ambient[0] && wcscmp(g_ui.ambient, s.shown.c_str())) { s.until = (std::max)(s.until, now + 20); if (now - s.from > 600) stop(30); return; }
        if (now < s.until) return;
        if (++s.line < int(t.lines.size())) { line(); return; }
        const int ti = s.talk;
        --s.line;
        s.sound = false;
        g_seen.insert(t.id);
        const bool done = t.at_once;
        stop(20);
        if (!done) runner_start(ti, 0);
        return;
    }
    if (now % 4 || now < s.rest || g_scene.on || g_run.on || g_ui.town.mode || g_ui.ambient[0] || at<int16_t>(lara, tr1::ITEM_HITPOINTS) <= 0) return;
    // A place she comes to in a car or on the run, too: ordinary talks wait until she stands (triggers_tick).
    for (size_t i = 0; i < g_script.zones.size(); ++i) {
        const Zone& z = g_script.zones[i];
        if ((z.level >= 0 && z.level != level) || !g_zone_armed[i] || !in_zone(z, lara)) continue;
        const int t = pick(g_script, level, Trigger::kEnter, z.id, w);
        if (t >= 0 && g_script.talks[t].captions) { g_zone_armed[i] = 0; begin(t); return; }
    }
    const int a = pick(g_script, level, Trigger::kAuto, std::string(), w);
    if (a >= 0 && g_script.talks[a].captions && (!g_script.talks[a].actions.empty() || speaker_off(g_script.talks[a], lara) < 14)) { begin(a); return; }
    for (const Talk& t : g_script.talks) {
        if (t.on != Trigger::kHear || (t.level >= 0 && t.level != level)) continue;
        const int k = g_script.npc_index(t.target);
        street::Pose p;
        const auto l = street_pose(lara);
        if (k < 0 || !folk::pose(size_t(k), p) || std::hypot(p.x - l.x, p.z - l.z) > float(t.ear) * errand::kMetre || std::fabs(p.y - l.y) > 1000) continue;
        const int i = pick(g_script, level, Trigger::kHear, t.target, w);
        if (i >= 0) { begin(i); return; }
    }
}
} // namespace captions

// Somebody rings her at home. It rings in the study for as long as a caller waits, and again after a while; she answers at the desk.
namespace phone {
// Where they stand, how near she has to be, and where and which way she stands while she speaks: the desk of the study, and
// the small table in the hall beside the front door (house_doors.h). The same calls ring at both.
struct Place { float x, y, z, reach; double sx, sz, yaw; };
constexpr Place kPlace[] = {{38822, -1280, 48720, 1.7f, 38.02, 47.94, -112}, {58262, 2560, 42600, 1.25f, 56.79, 41.297, 68}};
int at_place(uint8_t* lara) {               // the one within her reach, -1 none
    const auto a = street_pose(lara);
    for (int i = 0; i < 2; ++i) if (std::fabs(a.y - kPlace[i].y) < 700 && std::hypot(a.x - kPlace[i].x, a.z - kPlace[i].z) < kPlace[i].reach * float(kBlock)) return i;
    return -1;
}
int used = 0;                               // the one she has in her hand
int now = 0, since = 0, quiet = 90;
int caller = -1;
bool ringing() { return caller >= 0; }
// Lara's hand, and her place at the desk while she speaks (errands.inl, home_motion.inl).
bool speaking() { return g_scene.on && g_scene.talk >= 0 && g_script.talks[g_scene.talk].on == Trigger::kCall; }
bool speaking_at(int place) { return speaking() && used == place; }
void tick(uint8_t* lara, int level, const World& w) {
    ++now;
    if (level != 0 || g_scene.on || g_run.on || (w.flag("prologue") && !w.flag("called"))) { caller = -1; return; }
    const auto a = street_pose(lara);
    const bool inside = !sound::outdoors() && a.z < 80 * kBlock && a.x > 0 && a.x < 90 * kBlock;
    if (caller < 0) {
        if (--quiet > 0 || !inside || now % 15) return;
        caller = pick(g_script, level, Trigger::kCall, "home", w);
        since = now;
        if (caller >= 0) log("quest: the telephone rings (%s)", g_script.talks[caller].id.c_str());
        return;
    }
    if (now - since > 30 * 42) { caller = -1; quiet = 30 * 110; return; }        // they have given up; they will try again
    if (inside && (now - since) % 132 == 0) sound::play("manor_ring");
}
void answer(uint8_t* lara) {
    const int t = caller;
    caller = -1;
    quiet = 30 * 60;
    sound::stop("manor_ring");
    used = (std::max)(0, at_place(lara));
    place_item(lara, kPlace[used].sx, kPlace[used].sz);
    at<int16_t>(lara, tr1::ITEM_ROT_Y) = yaw_of(kPlace[used].yaw);
    lara_stand(lara);
    start_talk(t, 0);
}
} // namespace phone

// Cars that stand ready for her, and small things of a story's own.
namespace stock {
struct Car { int thing = -1; bool ready = false; int held = -1; bool leaves = false, gone = false; };        // held: a stalled one (life_stalled); leaves: it waits for a gap
std::vector<Car> cars;                      // parallel to g_script.cars
std::mutex gate;
std::vector<city::Moving> shown;            // the small things, for the render thread
std::vector<city::GuestLamp> burning;            // and those that are lamps
city::GuestLamp key{};                           // the light on two who talk, and when the lens last asked for it (light_talk)
ULONGLONG key_at = 0;
std::vector<int> mesh;                      // parallel to g_script.props; -2 not looked for
const void* of = nullptr;
int now = 0;
void reset(bool touch) {
    if (touch) for (const Car& c : cars) { if (c.thing >= 0) city::life_wheels_back(c.thing); if (c.held >= 0) city::life_stalled_back(c.held); }
    cars.assign(g_script.cars.size(), Car());
    mesh.assign(g_script.props.size(), -2);
    const std::lock_guard<std::mutex> hold(gate);
    shown.clear(); burning.clear();
}
// Where one of them is, level; false: it is not in the town.
bool where(size_t i, street::Pose& p) {
    if (i >= cars.size() || cars[i].thing < 0) return false;
    veh_rt::Drives d;
    if (veh_rt::drives(d) && d.thing == cars[i].thing) { p = {d.x, d.y, d.z, d.yaw}; return true; }
    float at_[3], q[4];
    double o[3]{};
    city::origin(o);
    if (!cityphys::where(cars[i].thing, at_, q)) return false;
    p = {float(at_[0] + o[0]), float(o[1] - at_[1]), float(at_[2] + o[2]), 2 * std::atan2(q[1], q[3])};
    return true;
}
bool driven(const std::string& id) {         // a [car] of the script, or a kind
    veh_rt::Drives d;
    if (!veh_rt::drives(d)) return false;
    if (id.empty() || id == d.kind) return true;
    const int i = g_script.car_index(id);
    return i >= 0 && size_t(i) < cars.size() && cars[size_t(i)].thing >= 0 && cars[size_t(i)].thing == d.thing;
}
bool stands(const std::string& id) {
    const int i = g_script.car_index(id);
    return i >= 0 && size_t(i) < cars.size() && cars[size_t(i)].held >= 0;
}
void order(const std::string& id, const std::string& what) {
    const int i = g_script.car_index(id);
    if (i < 0 || size_t(i) >= cars.size() || cars[size_t(i)].held < 0) return;
    if (what == "goes") cars[size_t(i)].leaves = true;
    else city::life_stalled_cranks(cars[size_t(i)].held, what == "starts");
}
void tick(const World& w) {
    if (cars.size() != g_script.cars.size() || mesh.size() != g_script.props.size()) reset(false);
    if (now++ % 10) return;
    if (g_sess.level != 0 || !city::ready() || !city::life_book() || !cityphys::ready()) {
        of = nullptr;
        for (auto& c : cars) c = Car();
        const std::lock_guard<std::mutex> hold(gate);
        shown.clear(); burning.clear();
        return;
    }
    if (of != city::file()) { of = city::file(); reset(false); }        // another city file, or the same opened again: its things are new
    for (size_t i = 0; i < cars.size(); ++i) {
        const Wheels& c = g_script.cars[i];
        const bool want = holds(c.when, w);
        if (c.stalled) {
            Car& q = cars[i];
            float at_[4];
            if (q.held >= 0 && !city::life_stalled_at(q.held, at_[0], at_[1], at_[2], at_[3])) { q.held = -1; q.leaves = false; }      // the town was loaded anew
            const float x = float(c.x * kBlock), z = float(c.z * kBlock);
            if (q.leaves) { if (q.held < 0 || city::life_stalled_off(q.held)) { q.held = -1; q.leaves = false; q.gone = true; log("quest: car %s drives off", c.id.c_str()); } }
            else if (want && q.held < 0 && !q.gone && guests::unseen(x, 1024, z)) q.held = city::life_stalled(c.kind.c_str(), x, z, float(c.yaw * kPi / 180), c.tint);
            else if (!want && q.held >= 0 && guests::unseen(x, 1024, z)) { city::life_stalled_back(q.held); q = Car(); }
            continue;
        }
        const double x = c.x * kBlock, z = c.z * kBlock, y = 2560 - double(city::height(float(x), float(z)));
        if (want && cars[i].thing < 0 && !cars[i].ready && guests::unseen(x, y, z)) {
            cars[i].thing = city::life_wheels(c.kind.c_str(), float(x), float(y), float(z), float(c.yaw * kPi / 180), c.tint);
            cars[i].ready = cars[i].thing < 0;                          // none left: not asked again and again
            log("quest: car %s %s", c.id.c_str(), cars[i].thing < 0 ? "is not to be had" : "stands ready");
        } else if (!want && cars[i].thing >= 0) {
            street::Pose p;
            if (!driven(c.id) && where(i, p) && guests::unseen(p.x, p.y, p.z)) { city::life_wheels_back(cars[i].thing); cars[i] = Car(); }
        }
    }
    static std::vector<city::Moving> next;
    static std::vector<city::GuestLamp> lamps;
    next.clear();
    lamps.clear();
    for (size_t i = 0; i < mesh.size(); ++i) {
        const Prop& c = g_script.props[i];
        if (mesh[i] == -2) { mesh[i] = city::prop(c.model.c_str()); if (mesh[i] < 0) log("quest: [prop %s]: no %s in the city", c.id.c_str(), c.model.c_str()); }
        if (mesh[i] < 0 || !holds(c.when, w)) continue;
        const float x = float(c.x * kBlock), z = float(c.z * kBlock);
        const auto at_ = folk::to_city(x, c.has_y ? float(c.y) : 2560.f - city::height(x, z), z);
        const float half = float(c.yaw * kPi / 360);
        city::Moving m{};
        m.p[0] = at_.x; m.p[1] = at_.y; m.p[2] = at_.z;
        m.q[1] = std::sin(half); m.q[3] = std::cos(half);
        m.mesh = uint32_t(mesh[i]);
        m.tint = c.tint | 0xFF000000u;
        m.seed = uint32_t(i) + 7;
        m.scale = float(c.scale);
        next.push_back(m);
        if (c.light > 0) lamps.push_back({{x, (c.has_y ? float(c.y) : 2560.f - city::height(x, z)) - float(c.lift), z}, float(c.light) * errand::kMetre, {1.f, .66f, .30f}, -float(c.power), false, {}});
    }
    const std::lock_guard<std::mutex> hold(gate);
    std::swap(next, shown);
    std::swap(lamps, burning);
}
} // namespace stock

// So many seconds, so many knocks, or until somebody sees her.
namespace watching {
struct Run { int ticks = 0; errand::Knocks knocks; bool on = false; };
std::vector<Run> runs;                      // parallel to g_script.watches
errand::P3 last;
bool rode = false, known = false;
bool seen(const Strain& q, uint8_t* lara) {
    const int k = g_script.npc_index(q.seer);
    street::Pose p;
    if (k < 0 || !folk::pose(size_t(k), p) || !cityphys::ready()) return false;
    const auto a = street_pose(lara);
    const auto from = folk::to_city(p.x, p.y - float(folk::eyes(size_t(k))), p.z), to = folk::to_city(a.x, a.y - 420, a.z);
    float range = float(q.metres);
    if (q.lit) {
        const auto inside = [&](const std::vector<std::string>& zones) {
            for (const auto& id : zones) {
                const int i = g_script.zone_index(id);
                if (i >= 0 && in_zone(g_script.zones[i], lara)) return true;
            }
            return false;
        };
        size_t n = 0;
        const auto* file = city::file();
        const auto* list = file ? file->get<city::Lamp>("LAMP", n) : nullptr;
        range *= errand::sight_scale(to, list, n, year::light(daylight::clock_ticks().load(std::memory_order_relaxed)).lamps, inside(q.windows), inside(q.shade));
    }
    bool glass = false;
    if (folk::here(size_t(k))) {
        const auto& actor = folk::cast[k];
        glass = actor.mode == folk::Player::Leads && actor.guide.paused > 0 && g_script.walks[actor.walk].glass;
    }
    if (!errand::in_view({p.x, p.y, p.z}, p.yaw, {a.x, a.y, a.z}, range, glass)) return false;
    const float f[3] = {from.x, from.y, from.z}, t[3] = {to.x, to.y, to.z};
    return !cityphys::ray(f, t, cityphys::SEE_FIXED).hit;
}
void show(const std::wstring& text, float share) {
    const float at_ = std::floor(share * 200) / 200;
    if (!wcscmp(g_ui.watch, text.c_str()) && g_ui.watch_share == at_) return;
    set_wstr(g_ui.watch, 64, text);
    g_ui.watch_share = at_;
    ui_dirty();
}
void tick(uint8_t* lara, const World& w) {
    if (runs.size() != g_script.watches.size()) runs.assign(g_script.watches.size(), Run());
    if (runs.empty()) return;
    veh_rt::Drives d;
    const bool drives = veh_rt::drives(d), rides = drives || bike_riding();
    const auto a = street_pose(lara);
    const errand::P3 at_ = drives ? errand::P3{d.x, d.y, d.z} : errand::P3{a.x, a.y, a.z};
    const bool same = known && rides == rode && std::hypot(at_.x - last.x, at_.z - last.z) < 1500;
    const float k = 30 / errand::kMetre;
    const float v[3] = {same ? (at_.x - last.x) * k : 0, same ? (at_.y - last.y) * k : 0, same ? (at_.z - last.z) * k : 0};
    last = at_; rode = rides; known = true;
    bool any = false;
    for (size_t i = 0; i < runs.size(); ++i) {
        const Strain& q = g_script.watches[i];
        Run& r = runs[i];
        if ((q.level >= 0 && q.level != g_sess.level) || w.flag(q.over) || !holds(q.when, w)) {
            // What has been knocked stays knocked while she only gets out for a moment.
            bool waits = r.on && q.knocks && !w.flag(q.over);
            for (const Cond& c : q.when) if (c.kind != Cond::kIs) waits = waits && holds({c}, w);
            if (!waits) r = Run();
            continue;
        }
        if (!r.on) { r = Run(); r.on = true; log("quest: watch %s", q.id.c_str()); }
        const bool still = g_scene.on || g_run.on;          // time spent in a talk is nobody's fault
        if (!still) ++r.ticks;
        bool over = q.seconds > 0 && r.ticks >= q.seconds * 30;
        if (q.knocks) {
            if (!same) r.knocks.step(0, 0, 0, !rides);      // she has got in or out, or was carried off: begin anew
            else if (r.knocks.step(rides ? speeds::old(v[0]) : v[0], rides ? speeds::old(v[1]) : v[1], rides ? speeds::old(v[2]) : v[2], rides) &&       // (the measure of errand_play.h: pace.h)
                     cfg_testing()) log("quest: watch %s: knock %d of %d (%.1f m/s)", q.id.c_str(), r.knocks.count, q.knocks, r.knocks.hardest);
            over = over || r.knocks.count >= q.knocks;
        }
        if (!q.seer.empty() && !still && r.ticks % 5 == 0) over = over || seen(q, lara);
        if (over) {
            g_flags.insert(q.over);
            log("quest: watch %s is over: %s", q.id.c_str(), q.over.c_str());
            r = Run();
            continue;
        }
        if (any || q.title.empty()) continue;
        any = true;
        if (q.seconds > 0) {
            const int left = (std::max)(0, int(q.seconds) - r.ticks / 30);
            wchar_t t[80];
            swprintf_s(t, L"%ls   %d:%02d", q.title.c_str(), left / 60, left % 60);
            show(t, 1 - float(r.ticks) / float(q.seconds * 30));
        } else if (q.knocks) show(q.title, 1 - float(r.knocks.count) / float(q.knocks));
        else show(q.title, 0);
    }
    if (!any && g_ui.watch[0]) show(L"", 0);
}
} // namespace watching

bool GameWorld::is(const std::string& what) const {
    static std::map<std::string, State> known;
    auto i = known.find(what);
    if (i == known.end()) i = known.emplace(what, state_of(what)).first;
    const State& q = i->second;
    uint8_t* const lara = tr1::lara_item();
    if (!lara) return false;
    const auto air = weather::effective(borough::day.ticks);
    switch (q.what) {
    case State::Night: return clock_between(year::hour(), 21, 30);
    case State::Rain: return air.rate > .12f && weather::snow() < .2f;
    case State::Snow: return weather::snow() > .12f;
    case State::Fog: return weather::fog() > .22f;
    case State::Wet: return air.wet > .35f;
    case State::Hour: return clock_between(year::hour(), q.from, q.to);
    case State::Dates: { const int d = year::today(); return q.from <= q.to ? d >= q.from && d <= q.to : d >= q.from || d <= q.to; }
    case State::Days: { const int d = year::today(); return (q.days >> year::weekday(d) & 1u) || ((q.days >> 7 & 1u) && year::holiday(d)); }
    case State::Driving: return stock::driven(q.who);
    case State::Riding: return veh_rt::is_riding() || bike_riding() || city::bus_aboard();
    case State::Lamps: return stock::driven("") ? veh_rt::lamps_lit() : year::light(daylight::clock_ticks().load(std::memory_order_relaxed)).lamps > .3f;
    case State::Still: {
        static street::Pose was{};
        static int since = 0, at_tick = -1;
        const auto a = street_pose(lara);
        if (at_tick != folk::now) {
            if (std::hypot(a.x - was.x, a.z - was.z) > 9) since = folk::now;
            was = a; at_tick = folk::now;
        }
        return folk::now - since > 12;
    }
    case State::Swimming: return at<int16_t>(tr1::lara_info(), tr1::INFO_WATER_STATUS) != 0;
    case State::Radio: { const int s = machines::station(); return q.who.empty() ? s > 0 : s == (q.who == "kingsmere" ? 1 : 2); }
    case State::Room: { const int r = city::rooms_here(); return r >= 0 && q.who == city::rooms_name(r); }
    case State::Near: {
        street::Pose p;
        const int k = g_script.npc_index(q.who);
        const auto a = street_pose(lara);
        return k >= 0 && folk::pose(size_t(k), p) && std::hypot(p.x - a.x, p.z - a.z) < q.from * errand::kMetre && std::fabs(p.y - a.y) < 1200;
    }
    case State::With: {
        street::Pose p;
        const int k = g_script.npc_index(q.who);
        const auto a = street_pose(lara);
        return k >= 0 && folk::here(size_t(k)) && folk::cast[size_t(k)].mode == folk::Player::Behind && folk::pose(size_t(k), p) && std::hypot(p.x - a.x, p.z - a.z) < 12 * errand::kMetre;
    }
    case State::Told: return machines::told(q.who.c_str());
    default: return false;
    }
}
