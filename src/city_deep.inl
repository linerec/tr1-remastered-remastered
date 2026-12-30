// Part of city_rooms.cpp, called under the room lock: the big stations (city_deep.h) in the game. S is the frame of the hall and the platforms
// of the square; High Street and the carriage are in their rooms' own metres.
namespace {
struct Deep {
    deep::Travel t;
    deep::Sound sound;
    const deep::Folk* sound_folk = nullptr;        // the same people as the picture, after their step
    deep::StationMix mix;
    int rooms[deep::kRooms] = {-1, -1, -1, -1};
    bool on = false;
    float lamps[deep::kRooms] = {1, 1, 1, 1};
    std::unique_ptr<deep::Folk> folk;                        // whoever is about down there, while she is; made anew when she comes back
    bool polish = true;
    bool peopled = false;
    std::map<std::string, int> models;
    float gone[3] = {};                                      // rooms_carried
} deep_;

V3 to_s(int room, const V3& p) { return room <= deep::Deep ? V3{p.x + deep::kFrom[room][0], p.y + deep::kFrom[room][1], p.z + deep::kFrom[room][2]} : p; }
V3 of_s(int room, const V3& p) { return room <= deep::Deep ? V3{p.x - deep::kFrom[room][0], p.y - deep::kFrom[room][1], p.z - deep::kFrom[room][2]} : p; }
const House& deep_house(int room) { return *g.room[size_t(deep_.rooms[room])].house; }
V3 deep_at(int room, float x, float y, float z) { return to_s(room, inside(deep_house(room), x, y, z)); }       // from city units
V3 deep_out(int room, const deep::Spot& p) { return outside(deep_house(room), of_s(room, {p.x, p.y, p.z})); }

void open_deep() {
    deep_ = Deep();
    deep_.polish = cfg_int(L"city",L"platform_polish",1)!=0;
    for (int& i:deep_.rooms) i=-1;
    for (float& lamp:deep_.lamps) lamp=1;
    for (int k = 0; k < deep::kRooms; ++k)
        for (size_t i = 0; i < g.room.size(); ++i) if (g.room[i].house && name_of(g.room[i].plan->name) == deep::kName[k]) deep_.rooms[k] = int(i);
    deep_.on = true;
    auto& t=deep_.t;
    for (int k=0;k<=deep::Ride;++k) deep_.on=deep_.on && deep_.rooms[k]>=0;
    for (int k=deep::South;k<deep::kRooms;++k) {
        if (deep_.rooms[k]<0) { t.full=false; continue; }
        const auto& r=g.room[size_t(deep_.rooms[k])];
        auto& layout=t.layout[k];
        for (uint32_t i=0;i<r.plan->uses[1];++i) {
            const Use& u=g.use[r.plan->uses[0]+i];
            if (u.reach<-500) layout.read(name_of(u.name).c_str(),{u.p[0],u.p[1],u.p[2]},-1000.f-u.reach);
        }
        if (!layout.finish(k==deep::Back ? 2 : 3)) { log("rooms: check tracks of %s",deep::kName[k]); t.full=false; }
        if (k==deep::Back) continue;
        const auto& m=layout.landing;
        g.line_.exit[k-deep::South]={under::South+k-deep::South,m.p.x,m.p.z,m.yaw*180/kPi,m.p.y};
    }
    g.line_.extended=t.full && deep_.on;
    g.line_.deep = deep_.on;
    if (deep_.on) log("rooms: the big stations are open");
}
// Which of them she is in. The hall and the platforms under its floor are one place; in a train she stays where the train belongs.
int deep_where(float x, float y, float z) {
    if (!deep_.on) return -1;
    const auto& t = deep_.t;
    if (t.aboard || t.tunnel) {
        const V3 p = deep_at(t.room, x, y, z);
        if (std::fabs(p.x - t.her.x) < 3 && std::fabs(p.z - t.her.z) < 3 && std::fabs(p.y - t.her.y) < 3) return t.room;
    }
    if (t.down > 0) return t.fell;                           // wherever it threw her
    const V3 s = deep_at(deep::Hall, x, y, z);
    if (std::fabs(s.x) < 33 && s.z > -34 && s.z < 33 && s.y > deep::kFloor - 2 && s.y < 28) return s.y > -1.2f ? deep::Hall : deep::Deep;
    if (t.on_track(deep::Deep, {s.x, s.y, s.z})) return deep::Deep;
    for (int k=deep::High; k<(t.full ? deep::kRooms : int(deep::Ride)+1); ++k) {
        const V3 p = deep_at(k, x, y, z);
        if (std::fabs(p.x) < deep::kSize[k][0] * .5f + .5f && p.z < .1f && p.z > -deep::kSize[k][1] - .8f && p.y > -1.5f && p.y < deep::kSize[k][2]) return k;
        if (k != deep::Ride && t.on_track(k, {p.x, p.y, p.z})) return k;
    }
    return -1;
}
// The room of rooms.trr she counts as in while she stands between two of them, on a stair or in a car out in the tunnel.
int deep_here(float x, float y, float z) { const int k = deep_where(x, y, z); return k < 0 ? -1 : deep_.rooms[k]; }

uint64_t deep_voice(const char* cue) {
    static const struct { const char* cue; uint64_t key; } clips[] = {
#include "city_deep_lines.inl"
        {"kd_at_south", 0xd690e56fb36dbd9aull},
        {"kd_at_sea", 0x37c03a4b5a12708bull},
        {"kd_at_ocean", 0x9c63dce9d9013697ull},
        {"kd_at_dock", 0x939d7d5d4995eb7cull},
        {"kd_next_south", 0xa860b7526e9fd580ull},
        {"kd_next_sea", 0x2f9c20212553ead3ull},
        {"kd_next_ocean", 0xa40769223d3d8a8bull},
        {"kd_next_dock", 0x0ccef2ad797eae21ull},
        {"kd_out_e", 0x301b5c0ccd4b5287ull},
        {"kd_out_w", 0x0262adb2119c6699ull},
        {"kd_end", 0x8c42957b28647d73ull},
        {"kl_roll", 0x03b9fe94078a2d0bull},
        {"kl_nap", 0x1f7f259b5221711eull},
        {"kl_home", 0xea386286564ab75eull},
        {"kl_dog", 0xbda4b4d00c5efa91ull},
        {"kl_tide", 0x0ef69a0fe3d55924ull},
        {"kl_chair", 0xbf3b67366738a485ull},
        {"kl_wave", 0xce4c8b86b334c92full},
        {"kl_case", 0xea976b41889ef4b2ull},
        {"kl_ship", 0xb81908e08b1e2f93ull},
        {"kl_shift", 0xdd3aa645b0ab1093ull},
        {"kl_boot", 0xd1a1ec67bc837515ull},
        {"kl_tie", 0x9a08885fd9b4f35aull},
    };
    for (const auto& clip : clips) if (!std::strcmp(clip.cue,cue)) return clip.key;
    return 0;
}
int in_bore();
bool tube_hit();
// o, along: where the station is drawn, if it is seen out of a tunnel
void crowd_deep(const float* o = nullptr, const float* along = nullptr) {
    auto& t = deep_.t;
    if (!deep_.folk) deep_.folk = std::make_unique<deep::Folk>();
    deep::Visit v;
    v.room = deep::Room(t.room); v.clock = t.clock; v.hour = t.hour; v.day = g.scene.day; v.weekday = g.scene.day % 7;
    v.lara = {t.her.x, t.her.y, t.her.z};
    t.glad = lasttrain::restored();
    v.midnight = t.midnight; v.outside = t.behind_gate(); v.glad = t.glad;
    v.travel=&t;
    v.line = t.line; v.serial = t.serial; v.coach = t.ahead;
    deep::Frame frame;
    frame.house(v.room, o ? o : deep_house(t.room).o, along ? along : deep_house(t.room).along);
    deep_.folk->step(v, frame);
    deep_.peopled = true;
    deep_.sound_folk = deep_.folk.get();                     // what they do is heard by city_deep_sound.cpp
    for (const deep::Cue& q : deep_.folk->cues) {
        const float d = std::hypot(q.p.x - t.her.x, q.p.z - t.her.z) + 3 * std::fabs(q.p.y - t.her.y);
        if (q.strip && (d < 9 || !std::strncmp(q.strip,"ub_",3))) {
            const auto key = deep_voice(q.strip);
            const int ms = key ? speech::length_ms(key) : 0;
            if (ms) {
                const V3 p = deep_out(t.room,{q.p.x,q.p.y,q.p.z});
                const float mouth[] = {p.x+kX0,kY0-p.y-640.f,p.z+kZ0};
                speech::say(key,mouth,speech::Face);
            }
            tell(say(q.strip),(std::max)(4.f,ms*.001f+.16f));
        }
    }
}
// For the crowd's list and for her shoulders.
void people_deep(std::vector<Person>& out) {
    if (!deep_.peopled || !deep_.folk) return;
    for (const Person& p : deep_.folk->people) { if (out.size() >= kPeople) return; out.push_back(p); }
}
int bodies_deep(float x, float y, float z, float reach, crowd::Body* out, int room) {
    int n = 0;
    if (deep_.peopled && deep_.folk) for (const Person& p : deep_.folk->people) {
        const auto& a = p.now;
        if (n >= room) break;
        if (std::hypot(a.p[0] - x, a.p[2] - z) > reach || std::fabs(a.p[1] - y) > 1.1f * M) continue;
        crowd::Body b;
        b.x = a.p[0]; b.y = a.p[1]; b.z = a.p[2]; b.yaw = a.yaw;
        b.vx = (a.p[0] - p.was.p[0]) / kTick; b.vz = (a.p[2] - p.was.p[2]) / kTick;
        if (seated(a.act)) b.trait |= crowd::Sits;
        const float tall = people_height(p.look);
        if (tall > .5f && tall < 1.5f) crowd::as_child(b, tall);
        b.who = 0x10000 + int(&p - deep_.folk->people.data());                     // theirs is a timetable: they are not pushed about
        out[n++] = b;
    }
    return n;
}
// The control step of the braid consumes the previous motion of each
// link, in level units. Give the loose end most of the draught.
void blow_braid(const House& house, float gust) {
    if (std::fabs(gust)<=.04f) return;
    for (int i=1;i<7;++i) {
        auto* move = reinterpret_cast<int32_t*>(g_base+tr1::RVA_HAIR_LINKS+size_t(i)*tr1::HAIR_STRIDE+0x28);
        move[0]+=int32_t(std::lround(house.along[0]*gust*i*.46f));
        move[2]+=int32_t(std::lround(house.along[1]*gust*i*.46f));
    }
}
void step_deep(uint8_t* item) {
    if (!deep_.on) return;
    auto& t = deep_.t;
    const float x = float(at<int32_t>(item, tr1::ITEM_POS_X)) - kX0, y = kY0 - float(at<int32_t>(item, tr1::ITEM_POS_Y)), z = float(at<int32_t>(item, tr1::ITEM_POS_Z)) - kZ0;
    const bool away = g.line_.busy() || g.ride.from >= 0;
    t.room = away ? -1 : deep_where(x, y, z);
    t.wet = g.scene.rain > .1f;
    t.hour = g.scene.hour;
    t.rate = g.scene.rate;
    t.timed=veh_rt::on_the_clock();
    t.sunday = g.scene.day == 0;
    V3 was;
    if (t.room >= 0) { was = deep_at(t.room, x, y, z); t.her = {was.x, was.y, was.z}; }
    const int from = t.room;
    t.mortal = !god_mod.on;
    t.step(kTick);
    if (t.room >= 0 && !t.down) blow_braid(deep_house(t.room), deep::draught(t, t.her));
    if (t.struck) {
        fight::shock(outcry::Rail,x,z); // CRY
        const V3 o = deep_out(t.room, {}), v = deep_out(t.room, t.blow);
        if (veh_rt::strike_lara(item, (v.x - o.x) * kTick, (v.z - o.z) * kTick, t.mortal)) log("rooms: struck by the train of line %d at %.1f m/s", t.bed < 0 ? t.near_ : t.bed, std::fabs(t.blow.x));
    }
    if (t.risen) { veh_rt::raise_lara(item); tell(say("kd_struck"), 6); }
    deep_.peopled = false;
    if (from < 0) return;
    int32_t* const eye = reinterpret_cast<int32_t*>(g_base + tr1::RVA_CAMERA_POS_X);
    int32_t* const aim = reinterpret_cast<int32_t*>(g_base + tr1::RVA_CAMERA_TARGET_X);
    int32_t* const pos = &at<int32_t>(item, tr1::ITEM_POS_X);
    if (t.minutes) year::pass(t.minutes);
    if (t.say) {
        const auto key = deep_voice(t.say);
        const float horn[] = {x+kX0,kY0-y-1000.f,z+kZ0};
        const int ms = key ? speech::announce(key,horn,t.aboard ? .21f : .39f,true) : 0;
        if (ms) {
            deep_.sound.hold_notice(ms*.001f+1.f);
            for (auto& r : deep_.mix.active) if (r.horn && r.left>.03f) r.left=.03f;
        }
        tell(say(t.say),(std::max)(5.f,ms*.001f+.16f));
    }
    if (t.cut.room >= 0) {
        // From the car at the platform into the room that is the same car, or back. She, the lens and what it looks at keep their places to
        // each other, so there is nothing to be seen of it.
        const House &a = deep_house(from), &b = deep_house(t.cut.room);
        const V3 to = deep_out(t.cut.room, t.cut.to), here{x, y, z};
        const float yaw = street_yaw(b, room_yaw(a, g.scene.pyaw) + t.cut.turn), turn = yaw - g.scene.pyaw, c = std::cos(turn), s = std::sin(turn);
        for (int32_t* q : {eye, aim}) {
            const float dx = float(q[0]) - kX0 - here.x, dy = kY0 - float(q[1]) - here.y, dz = float(q[2]) - kZ0 - here.z;
            q[0] = int32_t(std::lround(to.x + dx * c + dz * s + kX0)); q[1] = int32_t(std::lround(kY0 - to.y - dy)); q[2] = int32_t(std::lround(to.z - dx * s + dz * c + kZ0));
        }
        pos[0] = int32_t(std::lround(to.x + kX0)); pos[1] = int32_t(std::lround(kY0 - to.y)); pos[2] = int32_t(std::lround(to.z + kZ0));
        const int16_t d = int16_t(std::lround(turn * 32768.f / kPi));
        at<int16_t>(item, tr1::ITEM_ROT_Y) = int16_t(at<int16_t>(item, tr1::ITEM_ROT_Y) + d);
        int16_t* const view = reinterpret_cast<int16_t*>(g_base + tr1::RVA_MOVE_REF_YAW);
        view[0] = int16_t(view[0] + d); view[1] = int16_t(view[1] + d);
        t.room = t.cut.room; t.her = t.cut.to;
        g.offer = -1; g.offered.clear(); g.holding = false;
        crowd_deep();
        return;
    }
    crowd_deep();
    const V3 now{t.her.x + t.carried.x, t.her.y + t.carried.y, t.her.z + t.carried.z};
    if (!t.pushed && t.carried.x == 0 && t.carried.y == 0 && t.carried.z == 0) return;
    const V3 p = deep_out(t.room, {now.x, now.y, now.z}), stood = deep_out(t.room, t.her);
    deep_.gone[0] += p.x - stood.x; deep_.gone[1] -= p.y - stood.y; deep_.gone[2] += p.z - stood.z;
    const int32_t nx = int32_t(std::lround(p.x + kX0)), ny = int32_t(std::lround(kY0 - p.y)), nz = int32_t(std::lround(p.z + kZ0));
    if (!t.pushed || t.aboard) for (int32_t* q : {eye, aim}) { q[0] += nx - pos[0]; q[2] += nz - pos[2]; if (t.carried.y != 0) q[1] += ny - pos[1]; }
    pos[0] = nx; pos[2] = nz;
    if (t.carried.y != 0) pos[1] = ny;
    t.her = {now.x, now.y, now.z};
}
// While a train runs she stands in one room, wherever the line is. For the map she is on the way from one platform to the next; on the way
// round outside the town she leaves it at one side and comes back at the other.
bool deep_apparent(int32_t& x, int32_t& z) {
    const auto& t = deep_.t;
    if (!deep_.on || !t.tunnel || t.room != deep::Ride) return false;
    const int to = t.next(t.line);
    const auto end = [&](int line, float along) {
        const auto& r = t.rail(line);
        const int k = deep::platform(line);
        const V3 a = deep_out(k, {r.p.x + deep::Travel::ahead_of(line) * along, r.p.y, r.p.z});
        return a;
    };
    const float f = t.share(), u = f * f * (3 - 2 * f);
    V3 a = end(t.line, 40), b = end(to, -40);
    if (t.round()) {
        if (u < .5f) b = end(t.line, 40 + 900 * u); else a = end(to, -40 - 900 * (1 - u));
        const V3 p = u < .5f ? b : a;
        x = int32_t(std::lround(p.x + kX0)); z = int32_t(std::lround(p.z + kZ0));
        return true;
    }
    x = int32_t(std::lround(a.x + (b.x - a.x) * u + kX0)); z = int32_t(std::lround(a.z + (b.z - a.z) * u + kZ0));
    return true;
}
void dress_deep(Shared& s) {
    s.platform.room=-1;
    s.platform.cards.clear();
    s.dark = deep_.on ? deep_.t.dark : 0.f;
    if (!deep_.on) return;
    const auto& t = deep_.t;
    const float night = year::light(daylight::clock_ticks().load(std::memory_order_relaxed)).night;
    for (int k = 0; k < deep::kRooms; ++k) {
        if (deep_.rooms[k]<0) continue;
        auto& state = s.state[size_t(deep_.rooms[k])];
        float lamps = 1;
        deep::mood(t, deep::Room(k), night, lamps, state.day);
        state.lamps = deep_.lamps[k] = ease(deep_.lamps[k], lamps, .012f);
    }
    if (t.room < 0) return;
    if (t.room!=deep::Ride) s.platform.prepare(t,deep_.rooms[t.room==deep::Hall ? deep::Deep : t.room],deep_.folk.get(),deep_.polish);
    static std::vector<deep::Put> put;
    const auto fill = [&](int k) {
        put.clear();
        deep::dress(t, deep::Room(k), put);
        for (const deep::Put& p : put) {
            auto [q, fresh] = deep_.models.try_emplace(p.name, -1);
            if (fresh && (q->second = roomgl::model(p.name)) < 0) log("rooms: no model %s", p.name);
            if (q->second < 0) continue;
            roomgl::Extra e = {};
            e.room = deep_.rooms[k]; e.model = q->second;
            e.p[0] = p.p.x; e.p[1] = p.p.y; e.p[2] = p.p.z;
            const float cy = std::cos(p.yaw * .5f), sy = std::sin(p.yaw * .5f), cz = std::cos(p.tilt * .5f), sz = std::sin(p.tilt * .5f);
            e.q[0] = sy * sz; e.q[1] = sy * cz; e.q[2] = cy * sz; e.q[3] = cy * cz;
            e.scale = p.scale;
            e.step[0] = p.step.x; e.step[1] = p.step.y; e.step[2] = p.step.z;
            s.extras.push_back(e);
        }
    };
    if (deep_.peopled && deep_.folk) for (const deep::Extra& p : deep_.folk->things) {
        const int k = t.room > deep::Deep ? t.room : p.p.y > -1.2f ? int(deep::Hall) : int(deep::Deep);
        auto [q, fresh] = deep_.models.try_emplace(p.name, -1);
        if (fresh && (q->second = roomgl::model(p.name)) < 0) log("rooms: no model %s", p.name);
        if (q->second < 0) continue;
        const V3 a = of_s(k, {p.p.x, p.p.y, p.p.z});
        roomgl::Extra e = {};
        e.room = deep_.rooms[k]; e.model = q->second;
        e.p[0] = a.x; e.p[1] = a.y; e.p[2] = a.z;
        e.q[1] = std::sin(p.yaw * .5f); e.q[3] = std::cos(p.yaw * .5f);
        e.step[0] = p.step.x; e.step[1] = p.step.y; e.step[2] = p.step.z;
        s.extras.push_back(e);
    }
    fill(t.room);
    if (t.room == deep::Hall) fill(deep::Deep); else if (t.room == deep::Deep) fill(deep::Hall);
}
void deep_sound(citymix::Scene& s, const citymix::Bank& bank, const float ear[3]) {
    const auto& t = deep_.t;
    if (!deep_.on) return;
    if (const int n = t.room < 0 ? in_bore() : 0; n) {
        const V3 q = inside(*g.room[size_t(g.here)].house, ear[0], ear[1], ear[2]);
        const deep::Spot at_{q.x,q.y,q.z};
        deep_.sound.bore(t, n, at_, g.yaw, kTick, tube_hit());
        deep_.mix.add(deep_.sound, t, at_, g.yaw, kTick, s, bank);
        return;
    }
    if (t.room < 0) {
        if (deep_.mix.source) { deep_.mix = {}; deep_.sound = {}; }
        return;
    }
    const V3 p = deep_at(t.room, ear[0], ear[1], ear[2]);
    const deep::Spot listener{p.x,p.y,p.z};
    auto& sound = deep_.sound;
    sound.step(t, deep::bustle(t.hour,t.sunday), listener, g.yaw, kTick, deep_.sound_folk);
    deep_.mix.add(sound, t, listener, g.yaw, kTick, s, bank);
}
}
bool rooms_aboard() { return deep_.t.aboard || deep_.t.tunnel || deep_.t.sill; }
bool rooms_track() { return deep_.on && (deep_.t.bed >= 0 || (deep_.t.near_ >= 0 && climb::busy())); }
bool rooms_floor(float x, float feet, float z, float& y) {
    const auto& t = deep_.t;
    if (!deep_.on || t.room < 0 || t.room == deep::Ride) return false;
    const V3 p = deep_at(t.room, x, feet, z);
    if (t.aboard) {
        if (std::fabs(p.z - t.rail(t.line).p.z) > 2.4f) return false;
        y = deep_out(t.room, {p.x, t.rail(t.line).p.y + deep::kCarFloor, p.z}).y;
        return true;
    }
    for (int l = deep::firstLine(t.room); l < deep::lastLine(t.room); ++l) {       // the sill of an open door, over the gap
        const deep::Train q = t.now(l);
        if (!t.rail(l).opens(p.z-t.rail(l).p.z) || t.ends(l) || !q.there || q.speed > 0 || q.door < .3f || std::fabs(p.z - t.rail(l).p.z) > 2.05f || std::fabs(p.y - t.rail(l).p.y) > .8f) continue;
        for (int k = 0; k < 2 * deep::kCars; ++k) {
            if (std::fabs(p.x - t.rail(l).p.x - q.x - deep::car(k / 2) - (k % 2 ? deep::kDoor : -deep::kDoor)) > .85f) continue;
            y = deep_out(t.room, {p.x, t.rail(l).p.y + .02f, p.z}).y;
            return true;
        }
    }
    return false;
}
