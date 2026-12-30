// JOY climb. Run the untouched control step and the weighted one together,
// aligning their release ticks, then compare every point to the next grab.
namespace inspect {
struct Paths {
    int total = 0, grabs = 0, misses = 0, samples = 0, changed = 0;
    void compare(const Motion& a,const Motion& b) {
        ++samples;
        if (a.move != b.move || a.launch != b.launch || a.speed != b.speed || a.fall != b.fall ||
            size(sub(a.p,b.p)) || size(sub(a.face,b.face)) || a.grip.row != b.grip.row ||
            size(sub(a.grip.at,b.grip.at)) || a.effort.lunge != b.effort.lunge ||
            a.effort.strength != b.effort.strength) ++changed;
    }
    void walk(const Space& w,Motion old,Tick t,int delay) {
        Motion now = old;
        ++total;
        t.key.jump = true;
        old.control(w,t);
        for (int j = 0; j < delay; ++j) {
            now.step(w,t);
            check(now.load.gather == delay-j && now.load.sink > 0 && !now.launch,"gather with no dead tick");
            t.key.jump = j == 1; // a second tap is part of this launch
        }
        now.step(w,t);
        compare(old,now);
        t.key.jump = false;
        if (old.launch) {
            t.p = old.p; t.face = old.face; t.speed = old.speed; t.fall = old.fall;
            t.air = t.key.action = true;
            t.key.side = t.key.up = 0;
            for (int j = 1; j <= 36 && !old.held(); ++j) {
                t.fall += 6;
                t.p = add(add(t.p,mul(t.face,t.speed)),{0,-t.fall,0});
                old.control(w,t); now.step(w,t);
                compare(old,now);
            }
        } else {
            for (int j = 1; j < 14 && old.effort.lunge; ++j) {
                old.control(w,t); now.step(w,t);
                compare(old,now);
            }
        }
        if (old.held()) ++grabs; else ++misses;
    }
    void report(const char* name) const {
        std::printf("%s: %d leaps, %d grabs, %d still free, %d synchronized samples, %d changed\n",
            name,total,grabs,misses,samples,changed);
        check(total > 0 && !changed,"same trajectory, grip and landing");
    }
};

void compare_table(const Table& table) {
    Paths result;
    const int initial = allocations;
    for (int i = 0; i < table.count; ++i) {
        Hold h;
        if (!table.read(i,h) || (h.kind != Ledge && h.kind != Ladder && h.kind != Pipe)) continue;
        Motion from;
        const Point n{h.nx,0,h.nz}, at = mul(add(h.a,h.b),.5f);
        from.move = h.kind == Ledge ? Hang : Clinging;
        from.grip = {h,at,n,i}; from.face = mul(n,-1); from.age = 5;
        from.p = add(sub(at,{0,870,0}),mul(n,101));
        from.targets();
        Tick t = tick(at.y);
        t.p = from.p; t.face = from.face;
        for (int up : {0,1}) {
            t.key.up = up;
            result.walk({table},from,t,5);
        }
    }
    check(initial == allocations,"mapped leaps without allocations");
    result.report("HOLD midpoints, up and back");
}

void body_test() {
    const int initial = allocations;
    Paths result;
    scene = {};
    Space wall; wall.probe = probe;
    Tick t = tick(1870); t.p.z = -125; t.run = true; t.air = false;
    Motion on;
    on.step(wall,t);
    enable_body(false);
    Motion instant = on;
    t.key.jump = true;
    instant.step(wall,t);
    check(!instant.load.gather && instant.effort.lunge == 13,"switch off");
    enable_body(true);
    t.key.jump = false;
    for (int x : {-1,0,1}) for (int y : {-1,0,1}) {
        t.key.side = x; t.key.up = y;
        result.walk(wall,on,t,5);
    }
    t.key.jump = true; t.key.side = 0;
    Motion m = on;
    for (int j = 0; j < 5; ++j) {
        if (j == 4) { t.key.side = -1; t.key.up = 0; }
        m.step(wall,t); t.key.jump = t.key.action = false;
        check(m.p.y == on.p.y && m.load.sink > 0,"release does not cancel");
    }
    t.key.side = 0; m.step(wall,t); t.key.action = true;
    for (int j = 1; j < 14; ++j) m.step(wall,t);
    check(std::fabs(m.p.x+694.4f)<.1f && m.load.sink > 0,"last input, wall impact");
    result.walk(wall,m,t,3);
    t.key.jump = true; m = on; m.step(wall,t);
    t.hook = true; m.step(wall,t);
    check(!m.held() && !m.load.gather,"hook priority");
    t.hook = false; t.key.jump = false;
    Hold h[] = {edge(1500),edge(1980),{{500,1500,-1600},{-500,1500,-1600},0,1,Ledge,Hands}};
    Space w{{h,nullptr,3}};
    for (int kind : {Ledge,Pipe,Ladder,Rope,Bar,Line}) {
        h[0] = edge(1500);
        if (kind == Pipe || kind == Ladder || kind == Rope) h[0] = {{0,0,0},{0,3200,0},0,-1,uint16_t(kind)};
        else if (kind == Bar) h[0].kind = Bar;
        else if (kind == Line) h[0] = {{0,1500,0},{0,500,3400},0,0,Line};
        t = tick(1500);
        m = {}; m.step(w,t); m.age = 5;
        check(m.grip.h.kind == kind,"source kind");
        for (int x : {-1,0,1}) for (int y : {-1,0,1}) {
            t.key.up = y; t.key.side = x;
            result.walk(w,m,t,kind == Rope || kind == Bar || kind == Line ? 0 : 5);
        }
    }
    result.report("All launch directions and sources");
    h[0] = edge(1500); h[0].b.x = 0; h[0].flags = Hands;
    h[1] = {{158,1740,-262},{550,1740,-262},0,1,Ledge,Hands};
    w.table.count = 2;
    t = tick(1500); m = {}; m.step(w,t); m.age = 5;
    const Motion start = m;
    t.key.side = 1; m.step(w,t);
    check(m.load.hand == 1 && m.load.reach > 0 && m.load.aim.x == 158,"tap shows second ledge");
    const Point aim = m.load.aim;
    for (int j = 0; j < 3; ++j) m.step(w,t);
    check(m.load.reach == 1,"hold to stretch");
    Motion jump = m;
    t.key.side = 0;
    for (int j = 0; j < 7; ++j) m.step(w,t);
    check(!m.load.reach,"hand returned");
    t.key.side = 1; t.key.jump = true;
    for (int i = 0; i < 6; ++i) { jump.step(w,t); t.key.jump = false; }
    t.p = jump.p; t.face = jump.face; t.speed = jump.speed; t.fall = jump.fall;
    for (int i = 0; i < 5 && !jump.held(); ++i) {
        t.fall += 6; t.p = add(add(t.p,mul(t.face,t.speed)),{0,-t.fall,0}); jump.step(w,t);
    }
    check(jump.held() && !size(sub(aim,jump.grip.at)),"predicted grip taken");
    t = tick(1500); t.key.side = 1;
    m = start; m.effort.strength = .19f; m.step(w,t);
    check(!m.load.reach,"tired hand");
    w.table.count = 1;
    m = start; m.step(w,t); check(!m.load.reach,"empty side");
    float last = 0;
    for (float fall : {8.f,65.f,144.f}) {
        t = tick(1500); t.fall = fall;
        w.probe = probe;
        m = {}; m.step(w,t);
        check(fall == 8 ? !m.load.sink : m.load.sink > last && m.load.planted == 12,"proportional catch");
        last = m.load.sink;
        if (fall == 144) {
            Motion again = m;
            t.key.jump = true; again.step(w,t); t.key.jump = false;
            check(again.load.gather && !again.load.catch_left,"jump out of catch");
            again = m; t.key.side = -1; again.step(w,t); t.key.side = 0;
            check(again.side == -1 && again.load.catch_left <= 2 && again.load.sink > 0,"blended early climb");
        }
        bool recovering = false;
        for (int j = 0; j < 8; ++j) {
            const float before = m.load.sink;
            m.step(w,t);
            if (m.load.sink < before) recovering = true;
            check((!recovering || m.load.sink <= before) && m.load.sink >= 0,"no rebound");
        }
        check(!m.load.sink,"eight ticks to rest");
        w.probe = nullptr;
        m = {}; m.step(w,t); check(!m.load.planted,"air below lip");
    }
    h[0].kind = Bar;
    m = {}; m.step(w,t);
    check(m.move == Swing && m.load.sink > 0 && !m.load.planted,"swing through under bar");
    check(initial == allocations,"weighted controller no new");
}
}
