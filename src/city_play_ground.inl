// A visitor can learn the four notes by the studs at the back of the stones.
constexpr const char* notes[] = {"piano_12","piano_14","piano_16","piano_17","piano_19","piano_21","piano_23","piano_24"};
constexpr int tune[] = {1,4,2,6};
struct FloorPlay {
    int last = -1, note = -1, struck = -500, solved = -1, opened = 0, progress = 0, keyboard = -1;
    int active = -1, began = 0, echo = -1, splash = -1000, hops = 0, ride = -1, start = 0, played = -500;
    bool hard = false, launch = false;
    int seat = -1; // JOY bench
    V3 water, carry;
    float turn = 0;
    bool key(int id, int k, int tick) {
        if (id != keyboard || tick-played > 240) progress = 0;
        keyboard = id; played = tick;
        progress = tune[progress] == k ? progress+1 : int(k == tune[0]);
        if (progress != 4) return false;
        progress = 0; solved = id; opened = tick;
        return true;
    }
} floorplay;

int model(const File& f, const char* name) {
    size_t n;
    const auto* p = f.get<char>("PNAM",n);
    for (unsigned i = f.first_prop; n && i < f.first_chunk; ++i) {
        size_t len = strnlen(p,n);
        if (len >= n) break;
        if (!std::strcmp(p,name)) return int(i);
        p += len+1; n -= len+1;
    }
    return -1;
}
Place prop_place(const Thing& t, size_t i, Kind k) {
    float a = t.yaw*(2*pi/65536);
    Place q{k,{t.p[0],t.p[1],t.p[2]},std::cos(a),std::sin(a),t.seed,int(i)};
    q.wide = t.scale/4096.f;
    return q;
}
float paving(V3 p) { return town.floor(p) - (town.lies(p)&8 ? 48.f : 0.f); }
Place site(Kind k, float u, float v, float angle = 0) {
    Place q{k,{u*B,0,v*B},std::cos(angle*kDeg),std::sin(angle*kDeg),mix(unsigned(u*256+v))};
    q.p.y = paving(q.p);
    return q;
}
Place minster() {
    Place q = site(Steps,172,276,14);
    q.p.y = paving(q.at(-44*M,0,0))+.66f*M;
    return q;
}
#include "city_play_touch.inl" // JOY bots
void ground_places(const File& f) {
    replies::open(f); // JOY bots
    floorplay = {};
    size_t n;
    const auto* a = f.get<Thing>("THNG",n);
    std::vector<bool> seats; // JOY bench
    for (const char* name : {"yard97_park_seat_0","yard97_park_seat_1","yard97_stone_seat_0","yard97_stone_seat_1","yard97_memorial_seat_0","yard97_memorial_seat_1",
        "prom_bench0","prom_bench1","prom_bench2","prom_bench3","prom_bench4","prom_bench5","prom_bench6","prom_bench7","prom_bench8","prom_bench9","prom_bench10","prom_bench11"}) {
        const int k = model(f,name);
        if (k < 0) continue;
        if (seats.size() <= size_t(k)) seats.resize(size_t(k)+1);
        seats[size_t(k)] = true;
    }
    int bench = model(f,"bench"), limestone = model(f,"bench_stone"), fountain = model(f,"fountain");
    for (size_t i = 0; i < n; ++i) {
        if (a[i].mesh == bench || a[i].mesh == limestone || (a[i].mesh < seats.size() && seats[a[i].mesh])) town.add(prop_place(a[i],i,Bench)); // JOY bench
        if (a[i].mesh == fountain) town.add(prop_place(a[i],i,Jet));
    }
    size_t ng, nf;
    const auto* cells = f.get<uint16_t>("GRID",ng);
    const auto* fa = f.get<Facade>("FACD",nf);
    for (size_t i = 0; i < nf; ++i) {
        const auto& w = fa[i];
        for (unsigned j = 0; j < w.cols && w.grid+j < ng; ++j) {
            int m = cells[w.grid+j];
            uint32_t seed = w.seed^(j*2654435u);
            if (m < 37 || m > 42 || mix(seed)%64 != 24) continue;
            Place q{Keys,{w.o[0],w.o[1],w.o[2]},w.along[0],w.along[1],seed,int(w.grid+j)};
            q.p = q.at((float(j)+.5f)*w.cell[0],0,678);
            q.p.y = paving(q.p);
            town.add(q);
        }
    }
    const size_t count = town.all.size();
    for (size_t i = 0; i < count; ++i) {
        Place q = town.all[i];
        if (!front(q)) continue;
        unsigned k = mix(q.seed+709)%16;
        q.kind = k == 0 ? Chalk : k < 4 ? Pool : k < 8 ? Cover : Stone;
        q.p = q.at((k&1 ? -1 : 1)*560.f,0,q.kind == Cover ? 1240.f : 790.f);
        if ((town.lies(q.p)&16) || (town.lies(q.p)&7) == 6 || (q.kind == Chalk && (town.lies(q.p)&8))) continue;
        q.p.y = paving(q.p);
        q.citizen = q.home = q.window = -1;
        town.add(q);
    }
    auto west = minster();
    west.p = west.at(-40.87f*M,0,0); town.add(west);
    town.add(site(Swing,304,390)); town.add(site(Round,306.6f,390));
    town.add(site(Plank,304,387)); town.add(site(Ball,306.5f,387));
    town.add(site(Hammer,296,382)); Place deep = site(Pool,307,385); deep.wide = 2500; town.add(deep);
}
void spray(V3 p, int age, float amount) {
    if (age < 0 || age >= 25) return;
    for (int i = 0; i < 16; ++i) {
        float a = float(i)*2.4f, t = float(age)/(17+float(i%8)), r = 35+280*t;
        if (t < 1) put(BALL,p+V3{r*std::sin(a),amount*t*(1-t)*(260+float(i%5)*90),r*std::cos(a)},ry(a)*rx(.8f-1.6f*t)*scale(2,4+4*(1-t),2),0xACC7CB,.03f);
    }
}
void strike(int i, Place& q, int k) {
    auto& a = floorplay;
    if (g.her.busy || g.her.air || k < 0 || k > 7) return;
    const bool same = q.contact == g.tick-1 && q.tread == k && !g.was.air;
    q.contact = g.tick; q.tread = k;
    if (same) return;
    if (q.kind == Keys || q.kind == Steps) {
        sound(notes[k],g.her.p,1.3f);
        if (q.kind == Keys && a.key(i,k,g.tick)) {
            sound("gate",q.p);
            say({L"A small drawer springs out under the piano window.",L"\ud53c\uc544\ub178 \uac00\uac8c \ucc3d \uc544\ub798\uc5d0\uc11c \uc791\uc740 \uc11c\ub78d\uc774 \ud280\uc5b4\ub098\uc628\ub2e4."});
        }
    } else if (q.kind == Chalk) {
        a.hops = k == a.hops%8 ? k+1 : int(!k);
        sound("hit_stone",q.p,.26f,.8f+.09f*float(a.hops));
        if (a.hops == 8) sound("bell_cycle",q.p);
    } else if (q.kind == Pool) {
        a.splash = g.tick; a.water = g.her.p;
        sound(q.wide > 2000 ? "step_wade" : "step_puddle",q.p,.76f);
    } else if (q.kind == Cover) sound(notes[q.seed%8],q.p,.74f,.63f);
    else if (q.kind == Stone) sound("hit_stone",q.p,.53f,.68f);
    else return;
    q.had = true; a.last = i; a.note = k; a.struck = g.tick;
}
city::bench::Seat seat_of(const Place& q) { // JOY bench
    const float k = q.wide > .1f ? q.wide : 1;
    return {q.p.x,q.p.y,q.p.z,q.s,-q.c,.245f*M*k,.9f*M*k};
}
bool seat_free(const Place& q) {
    const float at[] = {g.her.p.x,g.her.p.y,g.her.p.z};
    return city::bench::offers(seat_of(q),at);
}
void use_ground(int i, Place& q, bool held) {
    auto& a = floorplay;
    if (city::bench::busy()) return;                        // the press gets her up (city_bench.cpp)
    a.active = i; a.began = g.tick; a.hard = held;
    if (q.kind == Bench) { // JOY bench: a press sits her down, a long one goes over it as before
        if (!held && seat_free(q)) { a.seat = i; return; }
        a.launch = true; sound("step_wood",q.p);
    }
    if (q.kind == Swing || q.kind == Round || q.kind == Plank || q.kind == Lamp || q.kind == Seat) {
        a.ride = a.ride == i ? -1 : i; a.start = g.tick;
        sound(q.kind == Lamp ? "clank" : "swing",q.p,.58f);
    }
    if (q.kind == Hammer) sound("hammer",q.p);
    if (q.kind == Ball) sound("ball",q.p);
    if (q.kind == Keys && a.solved == i)
        say({L"On a card inside. 'All the black notes are on the Minster steps.'",L"\uc548\ucabd \uce74\ub4dc\uc5d0 \uc801\ud600 \uc788\ub2e4. \u2018\uac80\uc740 \uac74\ubc18\uc740 \ubaa8\ub450 \ub300\uc131\ub2f9 \uacc4\ub2e8\uc5d0 \uc788\uc5b4\uc694.\u2019"});
}
void ride(int i, const Place& q, V3 d, float t) {
    auto& a = floorplay;
    const bool riding = a.ride == i;
    const float f = riding ? std::sin(t*2.26f) : 0;
    const float angle = riding ? t*1.58f : 0;
    const Mat m = face(q);
    V3 foot;
    if (q.kind == Swing) {
        for (float s : {-1.f,1.f}) for (float h : {-1.f,1.f})
            put(BOX,q.at(s*535,580,h*236),m*rx(-h*.386f)*scale(43,1270,43),0x274B42);
        block(q,0,1168,0,1170,60,56,0xA73327);
        for (float x : {-535.f,535.f}) {
            block(q,x,440,0,36,38,610,0x224940);
            for (float z : {-468.f,468.f}) block(q,x,24,z,112,94,105,0x999684);
        }
        const float z = 578*f, y = 1168-std::sqrt(sq(990)-z*z);
        foot = q.at(0,y,z);
        block(q,0,y-16,z,484,32,182,0xAA5730);
        for (float x : {-225.f,225.f}) {
            bead(q.at(x,1154,0),39,0xB88E5A);
            block(q,x,y-11,z,41,53,192,0x413830);
        }
        for (float s : {-225.f,225.f}) put(BOX,q.at(s,(1168+y)/2,z/2),m*rx(-std::asin(z/990))*scale(10,998,10),0xB2A984);
    } else if (q.kind == Round) {
        put(BALL,q.at(0,69,0),m*scale(562,72,562),0x29636A);
        block(q,0,325,0,58,427,58,0x26403B);
        bead(q.at(0,540,0),46,0xB49058);
        foot = q.at(305*std::cos(angle),132,305*std::sin(angle));
        for (int j = 0; j < 4; ++j) {
            const Mat r = m*ry(-angle-float(j)*pi/2);
            put(BOX,q.p,r*kit::move({0,314,407})*scale(35,390,34),0xAB3327);
            put(BOX,q.p,r*kit::move({0,510,407})*scale(353,30,31),0xE1C895);
        }
    } else if (q.kind == Plank) {
        block(q,0,110,0,160,220,330,0x304D49);
        float slope = riding ? f*.27f : sat((d.x+500)/1000)*-.22f+.11f;
        put(BOX,q.at(0,210,0),m*rz(slope)*scale(1390,45,201),0xAA6237);
        foot = q.at(519,234+519*std::sin(slope),0);
        for (float s : {-490.f,490.f}) block(q,s,321+s*std::sin(slope),0,36,189,30,0x2D5953);
    } else if (q.kind == Seat) foot = q.at(0,217,0);
    else {
        const float r = 277;
        foot = q.at(r*std::sin(angle*1.6f),0,r*std::cos(angle*1.6f));
        foot.y = paving(foot);
    }
    if (!riding) return;
    if (g.her.busy || g.her.air || t >= (q.kind == Lamp ? 2.5f : 7.f) || span(d) > sq(1300)) { a.ride = -1; return; }
    const V3 delta = foot-g.her.p;
    a.carry = g.her.p + delta*(std::min)(1.f,80/(length(delta)+.001f));
    a.turn = q.kind == Round ? .053f : q.kind == Lamp ? .084f : 0;
}
void ground_draw(int i, Place& q, V3 d) {
    auto& a = floorplay;
    int age = i == a.active ? g.tick-a.began : 9999;
    float t = float(age)/30;
    const bool on = std::fabs(d.y) < 390 && !g.her.busy && !g.her.air;
    if (q.kind >= Plank && q.kind <= Round && q.kind != Ball && q.kind != Hammer) { ride(i,q,d,float(g.tick-a.start)/30); return; }
    if (q.kind == Bench) return;
    if (q.kind == Jet) {
        if (span(d) > sq(4700)) return;
        // Fixed outlets on the three lips of props.fountain. Overlap
        // tapered stretches of each arc, then break up only at impact.
        const float clock_=float(g.tick%480)*pi/240;
        const float size=q.wide;
        const bool close=span(d)<sq(2900);
        for (int stream=0;stream<6;++stream) {
            const float angle=float(stream)*pi/3;
            for (int bowl=0;bowl<3;++bowl) {
                const float a0=angle+.42f*float(bowl);
                const float ca=std::cos(a0),sa=std::sin(a0);
                const float start=bowl==0?0.f:bowl==1?541.f:1117.f;
                const float h=bowl==0?2321.f:bowl==1?1882.f:1191.f;
                const float reach=bowl==0?408.f:bowl==1?435.f:555.f;
                const float drop=bowl==0?455.f:bowl==1?713.f:860.f;
                const float push=bowl==0?740.f:85.f;
                const float phase=clock_*5+angle*2+float(bowl);
                const int n=(bowl==0?6:3)+(close?1:0);
                const Mat radial=face(q)*ry(-a0);
                float r=start,y=h;
                for (int k=1;k<=n;++k) {
                    const float u=float(k)/n;
                    const float x1=start+reach*u+7*std::sin(phase-4*u)*u;
                    const float y1=h+push*u*(1-u)-drop*u*u;
                    const float radius=(bowl==0?11.f:15.f)*(1.f-.35f*u+.07f*std::sin(phase-8*u));
                    const float half=.59f*std::hypot(x1-r,y1-y);
                    put(BALL,q.at(ca*(r+x1)*.5f*size,(y+y1)*.5f*size,sa*(r+x1)*.5f*size),
                        radial*rz(std::atan2(r-x1,y1-y))*scale(radius*size,half*size,radius*size),
                        0x98C5D2,.16f);
                    r=x1; y=y1;
                }
                const float u=std::fmod(float(g.tick%16)/16+float(stream)*.21f,1.f);
                put(BALL,q.at(r*ca*size,y*size,r*sa*size),scale((40+43*u)*size,7*size,(40+43*u)*size),0xC2DFE4,.13f);
                if (close) bead(q.at((r+u*98)*ca*size,(y+348*u*(1-u))*size,(r+u*98)*sa*size),7*size,0xDCF2F4,.18f);
            }
        }
        if (on && g.tick%36 == 0) { sound("hit_water",q.p,.36f); q.had = true; }
        return;
    }
    if (q.kind == Hammer) {
        block(q,0,900,0,216,1800,95,0x74271F);
        block(q,0,890,51,51,1780,18,0xE1C490);
        for (int j = 1; j < 10; ++j) block(q,50,172.f*float(j),58,54,16,10,0xE8CC89);
        block(q,0,80,218,325,160,335,0x244A47);
        bead(q.at(0,1840,0),137,0xCDA65A);
        float u = sat(t*.88f);
        block(q,0,142+(a.hard ? 6360 : 3550)*u*(1-u),83,145,84,67,0xB43724);
        if (age == 17 && a.hard) { sound("bell_pub",q.p); shine(q.at(0,1840,90),320); }
        return;
    }
    if (q.kind == Ball) {
        if (on && span(d)<sq(225) && age > 110 && g.speed > 6) use_ground(i,q,false);
        float u = sat(t/3), dist = 1570*std::sin(pi*u);
        V3 p = q.at(dist,74+std::fabs(std::sin(3*pi*u))*(392-240*u),0);
        bead(p,73,0xB64B30); bead(p+V3{-15,27,-19},49,0xE8C582);
        if (age == 30 || age == 60 || age == 90) sound("ball",p,.5f);
        return;
    }
    if (q.kind == Steps) {
        if (on && std::fabs(d.x)<615 && std::fabs(d.z)<2400) strike(i,q,int((d.z+2400)/600));
        return;
    }
    if (std::fabs(d.y) > 2000 || span(d) > sq(5200)) return;
    if (q.kind == Keys || q.kind == Chalk) {
        const bool chalk = q.kind == Chalk;
        const float w = chalk ? 190.f : 221.f;
        if (on && std::fabs(d.x)<4*w && std::fabs(d.z)<260) strike(i,q,int(d.x/w+4));
        for (int k = 0; k < 8; ++k) {
            float x = (float(k)-3.5f)*w;
            Place tile = q; tile.p = q.at(x,0,0); tile.p.y = paving(tile.p);
            const bool hit = i == a.last && a.note == k && g.tick-a.struck < 13;
            if (chalk) {
                for (float z : {-178.f,178.f}) block(tile,0,6,z,w,4,10,0xE0D9C6);
                block(tile,-w/2,6,0,9,4,365,0xDFD9C2);
                if (hit || (i == a.last && k < a.hops)) bead(tile.at(0,11,0),19,0xDB8556);
                continue;
            }
            block(tile,0,hit ? 1.f : 9.f,0,w-5,18,480,k%2 ? 0xC6B9A4 : 0xD5CBBD,hit ? .62f : 0.f);
            if (k != 2 && k < 6) block(tile,w/2,26,-114,89,28,234,0x303134);
            for (int j = 0; j < 4; ++j) if (tune[j] == k)
                for (int l = 0; l <= j; ++l) bead(tile.at((float(l)-float(j)*.5f)*31,18,174),12,0xBC833D,.12f);
        }
        if (!chalk && a.solved == i) {
            float z = -590+256*ease(float(g.tick-a.opened)*.04f);
            block(q,-375,230,z,415,132,350,0x603B24);
            block(q,-375,300,z,294,7,180,0xF5E4B9);
            bead(q.at(-375,229,z+182),23,0xDFA754);
        }
        return;
    }
    if (q.kind == Pool && q.wide < 2000 && g.her.wet < .23f && g.her.rain < .12f) return;
    const bool pool = q.kind == Pool;
    const float r = pool ? (q.wide > 2000 ? 570.f : 337.f) : q.kind == Cover ? 166.f : 99.f;
    if (on && span(d) < sq(r)) strike(i,q,0);
    if (q.kind == Stone) put(BOX,q.at(0,4,0),face(q)*rz(i == a.last && g.tick-a.struck < 10 ? .116f : .024f)*scale(163,14,95),0x756E64);
    else if (pool) {
        if (art.n>=384) return;
        Mat slope=face(q)*scale(r,1,r*.74f);
        slope.m[1][0]=.5f*(town.floor(q.at(r,0,0))-town.floor(q.at(-r,0,0)));
        slope.m[1][2]=.5f*(town.floor(q.at(0,0,r*.74f))-town.floor(q.at(0,0,-r*.74f)));
        put(POOL_,q.at(0,5,0),slope,0xFFFFFF);
        auto& water=art.part[art.n-1];
        V3 at=q.local(a.water);
        water.tint[0]=at.x; water.tint[1]=at.z;
        water.seed=i==a.last ? float(g.tick-a.splash)/30 : 10.f;
    } else {
        float angle=i==a.last ? .098f*std::sin(float(g.tick-a.struck)*1.12f)*std::exp(-float(g.tick-a.struck)*.15f) : 0;
        put(FRAME_,q.p,face(q),0xFFFFFF);
        put(COVER_,q.at(0,2+153*std::abs(angle),0),face(q)*rz(angle),0xFFFFFF);
    }
}
void ground_step() {
    replies::step(); // JOY bots
    auto& a = floorplay;
    if (a.last >= 0) {
        const auto& q = town.all[a.last];
        if (span(g.her.p-q.p)>sq(2600) || (q.kind >= Pool && q.kind <= Cover && span(g.her.p-q.p)>sq(600))) a.last = -1;
    }
    spray(a.water,g.tick-a.splash,a.last >= 0 && town.all[a.last].wide > 2000 ? 2.7f : 1.f);
    if (!g.her.busy && (town.lies(g.her.p)&32) && g.her.p.y < -420 && g.speed > 7 && g.tick%15 == 0) a.echo = g.tick+6;
    if (g.tick == a.echo) sound("step_stone",g.was.p,.29f,.81f);
    if (a.ride >= 0 && (std::fabs(town.all[a.ride].p.y-g.her.p.y) > 900 || span(town.all[a.ride].p-g.her.p)>sq(1400))) a.ride = -1;
}
