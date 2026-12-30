// The accident belongs to the street. Its five marks lie on a single run of pavement.
enum Beat { Drip, Terrier, Flock, Wash, Scarf, Balloons, Carton, Gust, Papers, Kite, Berries, Buckets, Chimes, Gull, Duck, Top, Pin, Loose, End };
struct Trick { const char* name; Beat beat[5]; };
constexpr Trick tricks[] = {
    {"washing",{Drip,Terrier,Flock,Wash,Scarf}},
    {"post",{Gust,Papers,Terrier,Carton,Loose}},
    {"regatta",{Buckets,Drip,Duck,Gull,Scarf}},
    {"market",{Carton,Berries,Pin,Top,Terrier}},
    {"loft",{Chimes,Flock,Gust,Wash,Kite}},
    {"tea",{Top,Pin,Buckets,Drip,Duck}},
    {"parcel",{Terrier,Carton,Balloons,Gull,Loose}},
    {"wind",{Wash,Gust,Kite,Chimes,Flock}},
    {"fruit",{Gull,Berries,Terrier,Buckets,Carton}},
    {"practice",{Pin,Top,Chimes,Papers,Balloons}}
};
struct Accident {
    int which = -1, since = 0, street = -1, last = -1, day = 0;
    bool wet = false, done = false, evening = false;
    Place start{};
    V3 mark[6];
    int prop[End] = {};
    int running = -500;
} accident;
void streets() {
    accident = {};
    std::fill_n(accident.prop,End,-1);
    for (const auto& row : {std::pair<Beat,const char*>{Balloons,"nod_red_balloon"},{Top,"nod_top"},{Loose,"nod_bag"}}) {
        int m = model(*town.file,row.second);
        if (m >= 0) accident.prop[row.first] = m-int(town.file->first_prop);
    }
}
void loose(Beat what, V3 p, float yaw, float scale_) {
    if (art.props >= 12 || accident.prop[what]<0) return;
    Moving b = {};
    b.p[0] = p.x; b.p[1] = p.y; b.p[2] = p.z;
    b.scale = scale_; b.mesh = unsigned(accident.prop[what]); b.tint = 0xFFFFFFFF;
    b.q[1] = std::sin(yaw*.5f); b.q[3] = std::cos(yaw*.5f);
    art.prop[art.props++] = b;
}
void begin(const Place& q, int which, int street) {
    auto& a = accident;
    a.which = which; a.since = g.tick; a.start = q; a.street = street; a.last = -1;
    a.wet = g.her.rain > .09f || g.her.wet > .38f;
    a.running = -500;
    a.done = false; a.evening = g.her.hour >= 18; a.day = g.her.day;
    // Keep the line of flight over the pavement even where the terrace bends.
    int right = 0, left = 0;
    for (int j = 1; j <= 5; ++j) {
        float x = 1200.f*float(j);
        if (!(town.lies(q.at(x,0,710))&16)) right += (town.lies(q.at(x,0,-950))&16) ? 3 : 1;
        if (!(town.lies(q.at(-x,0,710))&16)) left += (town.lies(q.at(-x,0,-950))&16) ? 3 : 1;
    }
    for (int j = 0; j <= 5; ++j) {
        V3 p = q.at(float(j)*(right >= left ? 920.f : -920.f),0,front(q) ? 655.f : 130.f);
        for (int k = 0; k < 4 && (town.lies(p)&16); ++k) p = p+V3{q.s*266,0,-q.c*266};
        p.y = paving(p); a.mark[j] = p;
    }
}
// The temporary pulley is also a target during its beat.
bool running_line(Place& line) {
    const auto& a=accident;
    if (a.which<0 || a.done) return false;
    for (int k=0;k<5;++k) if (tricks[a.which].beat[k]==Wash && g.tick-a.since-40*k>=0 && g.tick-a.since-40*k<48) {
        line=a.start;
        line.p=lerp(a.mark[k],a.mark[k+1],.5f)+V3{0,2000,0};
        line.kind=Laundry; line.wide=2020; line.home=line.window=0;
        return true;
    }
    return false;
}
// Only the pedestal is stone. The vane turns on its brass ferrule.
void cock(const Accident& a, bool scarf) {
    Place q = a.start; q.p = a.mark[5];
    const Mat m = face(q);
    block(q,0,29,0,310,58,310,0x847B6D);
    block(q,0,247,0,224,394,224,0xACA08B);
    block(q,0,424,0,249,31,249,0x645849);
    block(q,0,461,0,297,43,297,0xACA08B);
    block(q,0,278,116,138,87,9,0x705031);
    put(COCK_,q.p,m,0xFFFFFF);
    if (!scarf || art.n>381) return;
    put(COLLAR_,q.p,m,0xFFFFFF,.05f);
    for (int j=0;j<2;++j) {
        put(MUFFLER,q.at(88,728,68+25.f*j),m*rz(j ? -.64f : .19f)*rx(-.31f)*scale(j ? .57f : .74f),
            0xFFFFFF,.05f,yeargl::LAUNDRY);
        art.part[art.n-1].seed = 10;
    }
}
void flight(V3 a,V3 b,float k,float seed,bool gull) {
    if (art.flying>=12) return;
    // Fly the High Street circuit in the space above this pavement.
    auto route = [&](float t) {
        auto loop = highstreet::circuit({}, {}, t,seed);
        auto d = unit(V3{b.x-a.x,0,b.z-a.z});
        return lerp(a,b,ease(t))+d*(loop.z*.052f)+V3{d.z*loop.x*.16f,loop.y*.34f,-d.x*loop.x*.16f};
    };
    float air = highstreet::spread(k), time = float(g.tick)/30;
    auto p = route(k);
    auto yaw = highstreet::turn(highstreet::bearing(b-a),highstreet::bearing(route(k+.002f)-p),air);
    art.birds[art.flying++] = {p,yaw,air,highstreet::roll(k),highstreet::flap(k,time,seed,gull),
        time*11*(1-air),.5f*(1-air),seed,time,gull};
}
void carry(const Place& q,float u,float arc,bool toVane) {
    const float yaw=std::atan2(q.s,q.c);
    V3 scarf = q.at(0,2100*(1-ease(u))+arc*642+(toVane ? 728*ease(u) : 85.f),0);
    scarf = scarf+face(q).turn({88*ease(u),0,68*ease(u)});
    float time=float(g.tick)/30, bank=.34f*std::sin(2*pi*u);
    float turn=pi*.5f-yaw+.32f*std::sin(5*u);
    // Keep the knitted end at the point of the bill until the last few yards.
    const Mat body=ry(turn)*rz(bank)*scale(1.62f*(1+.08f*std::sin(4.f)));
    V3 tip=body(V3{0,49,24}+rx(.74f).turn({0,30,47}));
    const float away=ease((u-.7f)/.3f);
    if (art.flying<12) art.birds[art.flying++]={scarf-tip+q.at(660*away,1240*away,820*away)-q.p,
        turn,1,bank,highstreet::flap(u,time,4,true),0,0,4,time,true};
    if (art.n>=384) return;
    put(MUFFLER,scarf,face(q)*rz(arc*.79f+.19f)*rx(-.31f-arc*.32f)*scale(1-.26f*away),0xFFFFFF,.05f,yeargl::LAUNDRY);
    art.part[art.n-1].seed=10;
}
void beat(Beat b, int k, int age) {
    auto& a = accident;
    float u = sat(float(age)/40), t = ease(u), arc = 4*u*(1-u), wind = a.wet ? .64f : 1.f;
    V3 p = lerp(a.mark[k],a.mark[k+1],t);
    Place q = a.start; q.p = p;
    const Mat m = face(q);
    const float yaw = std::atan2(q.s,q.c);
    const auto at = [&](float x,float y,float z = 0.f) { return q.at(x,y,z); };
    constexpr const char* fx[] = {"hit_water","dog","wings","hit_cloth","flag","rope","hit_box","flapboard","hit_cloth","halyard",
                                 "bottle_roll","clank","bell_cycle","gull_laugh","slap","roll_steel","bottles","hit_plastic"};
    if (!age) sound(b == Drip && !a.wet ? "hit_leaves" : fx[b],p,.57f,.91f+float(k)*.057f);
    if (b == Drip) {
        if (a.wet) {
            if (!k && a.start.kind == Awning && house.wet) return;
            for (int j = 0; j < 22; ++j) {
                const float r = sat(u*1.7f-float(j)*.022f);
                if (r < 1) put(BALL,at(float(j-11)*27,1180*(1-r*r),112*r),scale(13,58,12),0xC3DAE5,.39f);
            }
            spray(p,age-16,2);
        } else for (int j = 0; j < 7; ++j) {
            float f = float(j);
            put(BOX,at(std::sin(f+u*7)*234,1190*(1-u)+31*f,81*f),m*rz(u*8+f)*rx(f)*scale(69,7,38),0xAF7530);
        }
    } else if (b == Terrier) {
        actor(q,at(0,0),ActRun,u*1.33f,"dog");
        if (art.actors) { Actor& dog = art.actor[art.actors-1]; const auto d = a.mark[k+1]-a.mark[k]; dog.yaw = std::atan2(d.x,d.z); }
    } else if (b == Flock || b == Gull) {
        for (int j = 0; j < (b == Gull ? 1 : 7); ++j) {
            float f=float(j), h=sat((float(age)-f*.95f-1)/39);
            V3 d=face(q).turn({177*std::sin(4*f),3,194*f-266});
            auto from=a.mark[k]+d, to=a.mark[k+1]+d+face(q).turn({45*f,0,73*std::cos(f)});
            from.y=paving(from)+3; to.y=paving(to)+3;
            flight(from,to,h,f+2,b==Gull);
        }
    } else if (b==Wash) {
        q.p=lerp(a.mark[k],a.mark[k+1],.5f)+V3{0,2000,0};
        for (float s : {-1.f,1.f})
            put(BOX,q.at(505*s,-9.5f,0),m*rz(.019f*s)*scale(1011,9,9),0x9B8B6A);
        for (float x : {-1010.f,1010.f}) {
            block(q,x,0,-440,16,16,912,0x403837);
            bead(q.at(x,0,0),21,0xAF9756);
        }
        laundry(q,0,2020,float((std::min)(age,g.tick-a.running))/30);
    } else if (b==Scarf) {
        if (a.which || age<40) carry(q,u,arc,!a.which);
    } else if (b == Balloons) {
        for (int j = -1; j <= 1; ++j) loose(Balloons,at(177.f*float(j),480+2580*t+float(j)*166,77.f*float(j)),u,.88f);
    } else if (b == Gust || b == Papers) {
        for (int j = 0; j < 9; ++j) {
            float f = float(j);
            put(LETTER_,at(361*std::sin(f*2+5*u),12+arc*(680+f*116)*wind,463+331*std::cos(f+6*u)),
                m*ry(f+u*8)*rz(arc*(3*f+u*13))*scale(.88f+.13f*float(j%3)),0xFFFFFF);
        }
    } else if (b==Carton) {
        for (int j=-1;j<=1;++j) {
            float f=float(j);
            put(PARCEL_,at(201*f,65+arc*(301+82*f),143*f),m*ry(u*3+f)*rz(arc*(1.27f+f))*scale(1-.18f*std::abs(f)),0xFFFFFF);
        }
    } else if (b == Berries) {
        for (int j=0;j<8;++j) {
            float f=float(j), bounce=std::abs(std::sin(u*11+f))*arc;
            put(APPLE_,at(153*std::sin(f),42+bounce*(133+19*f),96*f),m*rz(u*10+f)*rx(f),j%2 ? 0xD43D25 : 0xF5AC3D);
        }
    } else if (b == Pin) {
        for (int j = 0; j < 5; ++j) put(BALL,at(float(j)*133,121-74*t),m*rz(-1.48f*ease(u*2-float(j)*.21f))*scale(41,119,41),0x376350);
    } else if (b == Chimes) {
        for (int j = -1; j <= 1; ++j) {
            put(HANDBELL,at(float(j)*193,1630),m*rz(.63f*std::sin(u*11+float(j)))*kit::move({0,-220,0}),0xFFFFFF);
            if (age == 15+10*j) sound(notes[4+j],p,.79f);
        }
    } else if (b == Kite) put(DART_,at(0,930+wind*arc*1490+510*t),m*rz(.54f*std::sin(7*u))*ry(.47f*arc),0xFFFFFF);
    else if (b == Duck) put(DUCK,at(0,35+arc*349),m*rz(.41f*arc),0xEFAB26);
    else if (b == Buckets && a.which==5) put(CHINA_,at(0,8+arc*218),m*rz(.47f*arc)*ry(t*4),0xFFFFFF);
    else if (b == Buckets) put(BUCKET,at(0,100+arc*237),m*rz(1.57f*t),0xC44229);
    else loose(b,at(0,arc*311+25),-yaw+u*(b == Top ? 55 : 3),.83f);
}
void chain_step() {
    auto& a = accident;
    if (a.which < 0 && (!g.her.busy || g.her.tug>=0)) {
        int i = house.at == g.tick ? house.active : g.visit.last == g.tick && !g.visit.looking ? g.visit.id :
                floorplay.struck == g.tick ? floorplay.last : floorplay.began == g.tick ? floorplay.active : -1;
        if (i >= 0) {
            const Place& q = town.all[i];
            if (q.kind == Awning || q.kind == Sign || q.kind == Shutter || q.kind == Shop ||
                ((q.kind == Door || q.kind == Stone || q.kind == Pool || q.kind == Cover) && mix(q.seed)%11 == 0)) {
                int street, crossing;
                streets_at(q.p.x/B,q.p.z/B,street,crossing);
                if (street >= 0) begin(q,q.kind == Awning ? 0 : street%10,street);
            }
        }
    }
    if (a.which < 0) return;
    int age = g.tick-a.since;
    if (span(a.start.p-g.her.p)>sq(20500) || a.day != g.her.day) { a.which = -1; return; }
    a.done = age >= 216;
    if (!a.which && span(a.mark[5]-g.her.p) < sq(9300)) cock(a,age >= 200 && (a.evening || g.her.hour < 18));
    if (!a.done) {
        for (int k = 0; k < 5; ++k) {
            int s = age-k*40;
            if (s < 0 || s >= 48) continue;
            Beat b = tricks[a.which].beat[k];
            if (k == 2 && a.wet && a.which) b = b == Drip ? Duck : Drip;
            beat(b,k,s); a.last = k;
        }
    }
}
