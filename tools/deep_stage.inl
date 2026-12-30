// The big stations as the game has them (city_deep.cpp, city_deep_folk.cpp), for cityview: "in kd_hall x y z yaw pitch hour fov [cNN|mNN]", metres of the room,
// c: seconds on the clock of the lines, m: seconds since midnight struck. Whoever looks stands where the lens is.
struct DeepStage {
    bool on = false, pinned=false;
    city::deep::Platform air;
    double epoch=0;
    city::deep::Travel t;
    city::deep::Folk folk;
    std::vector<city::deep::Put> put;
    std::map<std::string, int> models;
    int ids[city::deep::kRooms] = {-1, -1, -1, -1};
    double worst = 0, sum = 0; int n = 0;
    void open(const rooms::Plan* plan, size_t count) {
        for (int k = 0; k < city::deep::kRooms; ++k) for (size_t i = 0; i < count; ++i)
            if (city::deep::kName[k] == std::string(plan[i].name, strnlen(plan[i].name, 16))) ids[k] = int(i);
    }
    int room_of(const rooms::House* h) const { for (int k = 0; k < city::deep::kRooms; ++k) if (ids[k] >= 0 && roomgl::house(ids[k]) == h) return k; return -1; }
    void start(int room, float x, float y, float z, float hour, const std::string& mode) {
        using namespace city::deep;
        on = true;
        t = Travel();
        pinned=mode[0]=='p';
        if (pinned) epoch+=2.;                   // exact clock, including while settling the picture
        size_t plans, uses;
        const auto* plan=roomgl::file()->get<rooms::Plan>("PLAN",plans);
        const auto* marks=roomgl::file()->get<rooms::Use>("USES",uses);
        for (int k=South;k<kRooms;++k) {
            if (ids[k]<0 || !marks) { t.full=false; continue; }
            const auto& p=plan[ids[k]];
            for (unsigned i=0;i<p.uses[1];++i) {
                const auto& u=marks[p.uses[0]+i];
                if (u.reach<-500) {
                    const std::string key(u.name,strnlen(u.name,16));
                    t.layout[k].read(key.c_str(),{u.p[0],u.p[1],u.p[2]},-1000.f-u.reach);
                }
            }
            if (!t.layout[k].finish(k==Back ? 2 : 3)) t.full=false;
        }
        const float* f = room <= Deep ? kFrom[room] : kFrom[Hall];
        t.room = room == Deep && y - 1.5f > -kFloor - 1.2f ? int(Hall) : room;
        t.her = room <= Deep ? Spot{x + f[0], y - 1.5f + f[1], z + f[2]} : Spot{x, y - 1.5f, z};
        t.hour = hour;
        t.clock = 3000 * 96. + (mode[0] == 'c' ? atof(mode.c_str() + 1) : 24);
        if (pinned) t.clock=3000*96.+atof(mode.c_str()+1)-2.;
        if (mode[0] == 'm') { t.clock = 0; t.hour = .1f; t.midnight = float(atof(mode.c_str() + 1)); }
        if (room == Ride) { t.tunnel = true; t.aboard = true; t.line = 0; t.way = 40; t.speed = t.pace = 13; }
        worst = sum = 0; n = 0;
        for (int i = 0; i < 60; ++i) step();
    }
    void step() {
        using namespace city::deep;
        LARGE_INTEGER c0, c1, hz;
        QueryPerformanceFrequency(&hz);
        const int room = t.room;
        const Spot her = t.her;
        if (room != Ride) { t.step(1 / 30.f); t.room = room; t.her = her; }
        else { t.clock += 1 / 30.; t.way += 13 / 30.f; }
        Visit v;
        v.room = Room(room); v.clock = t.clock; v.hour = t.hour; v.weekday = 3;
        v.travel=&t;
        v.lara = {her.x, pinned ? her.y : her.y - 40, her.z};
        v.midnight = t.midnight; v.outside = t.behind_gate();
        v.line = t.line; v.serial = t.serial; v.coach = 1;
        const auto* h = roomgl::house(ids[room]);
        Frame frame;
        frame.house(v.room, h->o, h->along);
        QueryPerformanceCounter(&c0);
        folk.step(v, frame);
        QueryPerformanceCounter(&c1);
        const double ms = double(c1.QuadPart - c0.QuadPart) * 1000 / double(hz.QuadPart);
        worst = (std::max)(worst, ms); sum += ms; ++n;
    }
    int model(const char* name) {
        auto [q, fresh] = models.try_emplace(name, -1);
        if (fresh && (q->second = roomgl::model(name)) < 0) printf("no model %s\n", name);
        return q->second;
    }
    void draw(size_t count, float night) {
        using namespace city::deep;
        std::vector<roomgl::State> state(count);
        std::vector<roomgl::Extra> extras;
        const auto fill = [&](int k) {
            mood(t, Room(k), night, state[size_t(ids[k])].lamps, state[size_t(ids[k])].day);
            put.clear();
            dress(t, Room(k), put);
            for (const Put& p : put) {
                roomgl::Extra e = {};
                e.room = ids[k]; e.model = model(p.name);
                if (e.model < 0) continue;
                e.p[0] = p.p.x; e.p[1] = p.p.y; e.p[2] = p.p.z;
                const float cy = cosf(p.yaw * .5f), sy = sinf(p.yaw * .5f), cz = cosf(p.tilt * .5f), sz = sinf(p.tilt * .5f);
                e.q[0] = sy * sz; e.q[1] = sy * cz; e.q[2] = cy * sz; e.q[3] = cy * cz;
                e.scale = p.scale;
                extras.push_back(e);
            }
        };
        fill(t.room);
        if (t.room == Hall) fill(Deep); else if (t.room == Deep) fill(Hall);
        for (const Extra& p : folk.things) {
            const int k = t.room > Deep ? t.room : p.p.y > -1.2f ? int(Hall) : int(Deep);
            roomgl::Extra e = {};
            e.room = ids[k]; e.model = model(p.name);
            if (e.model < 0) continue;
            const float* f = k <= Deep ? kFrom[k] : nullptr;
            e.p[0] = p.p.x - (f ? f[0] : 0); e.p[1] = p.p.y - (f ? f[1] : 0); e.p[2] = p.p.z - (f ? f[2] : 0);
            e.q[1] = sinf(p.yaw * .5f); e.q[3] = cosf(p.yaw * .5f);
            extras.push_back(e);
        }
        // Viewer comparisons at an identical instant: without the
        // platform batch, without contact, without floor reflections.
        if (t.room!=Ride && !(card::trial & 1048576)) {
            air.prepare(t,ids[t.room==Hall ? Deep : t.room],&folk);
            if (card::trial & 2097152) air.contacts=false;
            if (card::trial & 4194304) air.polish=false;
            if (!air.contacts || !air.polish) {
                auto& c=air.cards;
                c.erase(std::remove_if(c.begin(),c.end(),[&](const Card& a) {
                    return (!air.contacts && (a.kind==0 || a.kind==9)) || (!air.polish && a.kind==10);
                }),c.end());
            }
        } else air.room=-1;
        roomgl::set(state, extras, {}, &air);
    }
};
