// Compose in the street's axes on the control side. Only finished pictures cross threads.
struct Actor { V3 p; float yaw, since; const char* kind; uint32_t seed; Act act; int look; };
struct Picture {
    yeargl::Item part[384];
    yeargl::Glow light[16];
    highstreet::Bird birds[12];
    int flying = 0;
    Actor actor[5];
    Moving prop[12];
    int covers[5], covered = 0; // JOY bots
    int n = 0, lamps = 0, actors = 0, props = 0, hide = -1;
    void clear() { covered = n = flying = lamps = actors = props = 0; hide = -1; } // JOY bots
    void copy(const Picture& a) {
        covered = a.covered; std::copy_n(a.covers,covered,covers); // JOY bots
        flying = a.flying; std::copy_n(a.birds,flying,birds);
        n = a.n; lamps = a.lamps; actors = a.actors; props = a.props; hide = a.hide;
        std::copy_n(a.part,n,part); std::copy_n(a.light,lamps,light);
        std::copy_n(a.actor,actors,actor); std::copy_n(a.prop,props,prop);
    }
} art, shown;
std::mutex gate;
void publish() { std::lock_guard<std::mutex> lock(gate); shown.copy(art); }
Mat face(const Place& q) {
    Mat m;
    m.m[0][0] = q.c; m.m[0][2] = q.s; m.m[2][0] = q.s; m.m[2][2] = -q.c;
    return m;
}
void put(Id model, V3 p, const Mat& m, uint32_t colour, float lit = 0, yeargl::Move motion = yeargl::STILL) {
    if (art.n >= 384) return;
    auto& a = art.part[art.n++];
    a = {}; a.mesh = model; a.glow = lit; a.move = motion;
    if (model == BALL || model == BOX) a.loose = -2; // small solids in the street
    p = p+m.t;
    for (int i = 0; i < 3; ++i) {
        const float c = float((colour >> (16-i*8)) & 255)/255.f;
        a.tint[i] = c*c;
        std::copy_n(m.m[i],3,a.m[i]);
    }
    a.m[0][3] = p.x; a.m[1][3] = p.y; a.m[2][3] = p.z;
}
void block(const Place& q, float x, float y, float z, float w, float h, float d, uint32_t rgb, float lit = 0) {
    put(BOX,q.at(x,y,z),face(q)*scale(w,h,d),rgb,lit);
}
void bead(V3 p, float r, uint32_t colour, float light = 0) { put(BALL,p,scale(r),colour,light); }
void shine(V3 p, float r, float power = .6f) {
    if (art.lamps < 16) art.light[art.lamps++] = {{p.x,p.y,p.z},r,{power,power*.63f,power*.26f},30000};
}
void actor(const Place& q, V3 p, Act act, float time, const char* kind, int look = -1) {
    if (art.actors < 5) art.actor[art.actors++] = {p,std::atan2(q.s,-q.c),time,kind,q.seed,act,look};
}
#ifndef CITY_PLAY_TEST
void render(const int* mesh, std::vector<yeargl::Item>& items, std::vector<yeargl::Glow>& lights,
            std::vector<Moving>& props, std::vector<Person>& folk) {
    static Picture a;
    { std::lock_guard<std::mutex> lock(gate); a.copy(shown); }
    static int old[5], count = 0; // JOY bots
    for (int i=0;i<count;++i) if (std::find(a.covers,a.covers+a.covered,old[i])==a.covers+a.covered) hide(unsigned(old[i]),false);
    for (int i=0;i<a.covered;++i) if (std::find(old,old+count,a.covers[i])==old+count) hide(unsigned(a.covers[i]),true);
    count = a.covered; std::copy_n(a.covers,count,old);
    static int hidden = -1;
    if (a.hide != hidden) {
        if (hidden >= 0) hide(unsigned(hidden),false);
        if (a.hide >= 0) hide(unsigned(a.hide),true);
        hidden = a.hide;
    }
    for (int i = 0; i < a.n; ++i) {
        items.push_back(a.part[i]); items.back().mesh = mesh[a.part[i].mesh];
    }
    for (int j=0;j<a.flying;++j) highstreet::perform(a.birds[j],items);
    props.insert(props.end(),a.prop,a.prop+a.props);
    lights.insert(lights.end(),a.light,a.light+a.lamps);
    for (int i = 0; i < a.actors; ++i) {
        const Actor& h = a.actor[i];
        Person p = {};
        p.now.p[0] = h.p.x; p.now.p[1] = h.p.y; p.now.p[2] = h.p.z;
        p.now.yaw = h.yaw; p.now.act = p.before = uint8_t(h.act);
        p.now.since = h.since;
        if (h.act == ActRun) p.now.walked = h.since*2.4f;
        p.was = p.now;
        p.look = uint16_t(h.look < 0 ? people_look(h.kind,h.seed) : unsigned(h.look));
        p.wears = people_wears(p.look,h.seed);
        folk.push_back(p);
    }
}
#endif
