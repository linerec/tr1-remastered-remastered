// First demand a successful control, then close its approach with a
// temporary solid in this process's collision world. No city file is saved.
std::map<string,int> proofs;
template<class Try> void blockTrial(string name,P a,Try test) {
    auto& hits=proofs[name];
    if(hits>=10) return;
    auto ok=[](Attempt r){return r.took && r.used && r.left;};
    if(!ok(test())) return;
    cp::walls::Outline o{};
    o.n=1; o.x[0]=a.x; o.z[0]=a.z; o.r=1600;
    o.low=a.y-2600; o.high=a.y+3400; o.kind=cp::BUILDING; o.index=-2;
    o.cover[0]=-cp::walls::kHidden;
    cp::machinery(&o,1,0,0);
    bool caught=!ok(test());
    cp::machinery(nullptr,0,0,0);
    if(caught && ok(test())) ++hits;
}
bool challenge() {
    int base=world.table.count;
    for(int i=0;i<base+cl::wall_grips.count;i++) {
        cl::Hold h;
        if(!(i<base?world.table.read(i,h):cl::wall_grips.read(i-base,h))) continue;
        string name=kinds[h.kind];
        if(proofs[name]>=10) continue;
        for(int j:{3,1,2,0}) blockTrial(name,h.kind==cl::Ledge || h.kind==cl::Bar || h.kind==cl::Awning?mean(h.a,h.b):h.a,
            [&]{return climb(h,i,j,1);});
    }
    size_t n;
    auto p=city::file.get<Platform>("PLAT",n);
    for(int i=0;i<int(n) && proofs["stair"]<10;i++) {
        if(p[i].flags&1024 || fabs(p[i].a.y-p[i].b.y)<1 || p[i].half<.45f*M) continue;
        P d=way(p[i].a,p[i].b);
        blockTrial("stair",p[i].a,[&]{return crossWay(shift(p[i].a,d,-160),shift(p[i].b,d,160),1);});
    }
    auto doors=city::file.get<Entrance>("DOOR",n);
    for(int i=0;i<int(n);i++) {
        float yaw=doors[i].deg*.01745329252f;
        P d{sinf(yaw),0,cosf(yaw)},a=doors[i].p;
        blockTrial("door",a,[&]{return crossWay(shift(a,d,-570),shift(a,d,570),1);});
    }
    for(int i=0;i<int(count);i++) {
        auto& t=props[i];
        if(t.reach<=0) continue;
        bool seat=nameOf(i)=="bench";
        if(!seat && nameOf(i)!="greens_garden_gate") continue;
        float yaw=t.yaw*.000095873799f;
        P d{sinf(yaw),0,-cosf(yaw)},a{t.p[0],t.p[1],t.p[2]};
        blockTrial(seat?"seat":"gate",a,[&]{return crossWay(shift(a,d,670),shift(a,d,seat?290.f:-560.f),1,seat);});
    }
    ty::load(city::section);
    for(int i=0;i<int(table.count);i++) {
        auto& t=table.row[i];
        string name=t.kind==ty::CHUTE?"slide":t.kind==ty::LIFT?"lift":"toy";
        if(proofs[name]>=10) continue;
        for(int j:{3,1,0,2}) blockTrial(name,pt(t.first),[&]{
            ty::Tick reset; reset.free=false; ty::step(reset);
            return toyTry(i,1,j);
        });
    }
    auto gaps=city::file.get<ty::Gap>("GAPS",n);
    for(int i=0;i<int(n) && proofs["gap"]<10;i++) {
        const auto& g=gaps[i];
        if(g.zones<2 || size_t(g.first)+g.zones>table.points || g.flags&2) continue;
        blockTrial("gap",pt(g.first),[&]{
            ty::Tick reset; reset.free=false; ty::step(reset);
            return gapTry(g,1);
        });
    }
    bool ok=proofs.size()==16;
    for(auto& p:proofs) { printf("%s %d/10\n",p.first.c_str(),p.second); ok&=p.second==10; }
    return ok;
}
