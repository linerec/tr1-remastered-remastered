// The player can offer an end to a post, then travel it either way.
// Fittings from play have priority over the ordinary street furniture.
struct Fixture { int kind=0,id=-1; V p{}; };
struct Line { V a{},b{}; int day=0; float sag=0; bool live=false; };
struct Lines {
    Line lines[8]{};
    int next=0;
    Fixture nearby[512]{},extra[128]{},tug{};
    int count=0,added=0,pullTime=0,cellX=-1000,cellZ=-1000;
    int day=0;
    void add(int kind,int id,V p) {
        if (count<512) nearby[count++]={kind,id,p};
    }
    void update(World& w) {
        if (pullTime>0) --pullTime;
        if (!w.town) return;
        day=(year::today()+365-(year::hour()<6?1:0))%365;
        for (auto& l:lines) if (l.live && l.day!=day) l.live=false;
        V c=cityPoint(w.feet);
        int x=int(c.x/8192),z=int(c.z/8192);
        if (x==cellX && z==cellZ) return;
        cellX=x; cellZ=z; count=0;
        size_t nt=0,nf=0,ng=0;
        auto* things=static_cast<const city::Thing*>(city::section("THNG",nt));
        auto* fronts=static_cast<const city::Facade*>(city::section("FACD",nf));
        auto* grid=static_cast<const uint16_t*>(city::section("GRID",ng));
        int first=int(city::first_prop()),rail=city::prop("railing"),post=city::prop("bollard");
        int quay=city::prop("bollard_quay"),bells=city::prop("minster_bells"),hat=city::prop("shore_statue");
        for (size_t i=0;things && i<nt/sizeof(*things);++i) {
            const auto& t=things[i];
            if (fabsf(t.p[0]-c.x)>22528 || fabsf(t.p[2]-c.z)>22528) continue;
            int mesh=int(t.mesh)-first;
            float size=t.scale/4096.f;
            V p=levelPoint(vec(t.p));
            if (mesh==rail || mesh==post || mesh==quay) add(mesh==rail?Rail:Bollard,int(i),
                p-down*((mesh==rail?470.f:mesh==post?452.f:290.f)*size+14));
            if (mesh==bells || mesh==hat) add(mesh==bells?Bell:Hat,int(i),p-down*((mesh==bells?720.f:1940.f)*size));
        }
        for (size_t i=0;fronts && grid && i<nf/sizeof(*fronts) && count<512;++i) {
            const auto& f=fronts[i];
            V a=levelPoint(vec(f.o)),u{f.along[0],0,f.along[1]},n{u.z,0,-u.x};
            V to=w.feet-a;
            if (fabsf(dot(to,n))>22528 || dot(to,u)<-22528 || dot(to,u)>22528+f.cols*f.cell[0]) continue;
            for (unsigned j=0;j<unsigned(f.rows)*f.cols && f.grid+j<ng/2;++j) {
                int m=grid[f.grid+j];
                bool shutter=m>=6 && m<=9;
                if (!shutter && m!=39) continue;
                if (shutter && (f.grid+j)%5!=0) continue;
                V p=a+u*((j%f.cols+.5f)*f.cell[0])-down*((j/f.cols+(shutter?.31f:.70f))*f.cell[1]);
                if (len(flat(p-w.feet))>22528) continue;
                add(shutter?Shutter:Lever,int(f.grid+j),p+n*(shutter?86.f:530.f));
            }
        }
    }
} routes;
void resetLines() { routes=Lines{}; }
void World::fixtures(Search& out) const {
    auto offer=[&](Fixture f) {
        if (f.kind==Rail || f.kind==Bollard || out.quick) return;
        V p=f.p+unit(out.from-f.p)*12;
        out({p,p,{},f.kind==Shutter?cityphys::WOOD:cityphys::STEEL,f.id,f.kind,false});
    };
    for (int i=0;i<routes.added;++i) offer(routes.extra[i]);
    if (town) for (int i=0;i<routes.count;++i) offer(routes.nearby[i]);
    if (!town && game::level()==0) {
        offer({Bell,-1,{115200,-9540,84480}});
        offer({Bell,-2,{112.26f*1024,-9790,80.79f*1024}});
    }
}
bool tug(Target t) {
    if (!t.edge.pull) return false;
    routes.tug={t.edge.pull,t.edge.id,t.p}; routes.pullTime=4;
    if (t.edge.pull==Bell && t.edge.id<0) sound::play("bell");
    noise(Whip,t.p,t.edge.matter);
    return true;
}
V onLine(const Line& l,float t) { return mix(l.a,l.b,t)+down*(4*l.sag*t*(1-t)); }
void showLines(World& w,Picture& p) {
    if (!w.town) return;
    for (auto& l:routes.lines) if (l.live && len(l.a-w.feet)<33000) {
        if (w.ray(l.a,l.b).hit) { l.live=false; continue; }
        p.line(l.a,l.b,l.sag);
    }
}
bool line(World& w,uint8_t* it,Input k) {
    if (!w.town) return false;
    V hand=w.feet-down*reach;
    if (k.tie && gear.ties && s.rope.n==1 && !s.aiming) {
        float dist=800;
        V end{};
        auto choose=[&](Fixture f) {
            if (f.kind!=Rail && f.kind!=Bollard) return;
            float d=len(f.p-hand);
            if (d>=dist || len(f.p-s.anchor.p)>gear.range || len(f.p-s.anchor.p)<800 ||
                w.ray(s.anchor.p,f.p).hit || w.ray(hand,f.p).hit) return;
            dist=d; end=f.p;
        };
        for (int i=0;i<routes.added;++i) choose(routes.extra[i]);
        for (int i=0;i<routes.count;++i) choose(routes.nearby[i]);
        if (dist<800) {
            auto& l=routes.lines[routes.next++%8];
            l={s.anchor.p,end,routes.day,sag(w,s.anchor.p,end,9),true};
            s.rope={}; s.holding=false;
            fall(it,{}); noise(Bite,end,cityphys::STEEL); return true;
        }
    }
    if (k.tie && !s.attached() && !s.aiming) {
        for (int i=0;i<8;++i) {
            const auto& l=routes.lines[i];
            if (!l.live) continue;
            V axis=l.b-l.a;
            float t=clamp(dot(hand-l.a,axis)/hi(1,dot(axis,axis)),0,1);
            float step=clamp(dot(w.feet-l.a,axis)/hi(1,dot(axis,axis)),0,1);
            bool walk=len(onLine(l,step)-w.feet)<245 && fabsf(unit(axis).y)<.52f;
            if (walk) t=step;
            if ((!walk && len(onLine(l,t)-hand)>320) || w.ray(hand,onLine(l,t)).hit) continue;
            s.ride=i; s.along=t; s.travel=0; s.holding=true; s.balance=walk; s.beats=0;
            pose(it,walk?game::ST_STOP:game::ST_HANG,walk?game::ANIM_STOP:96); break;
        }
    }
    if (s.ride<0) return false;
    auto& l=routes.lines[s.ride];
    if (!l.live || k.jump || w.ray(l.a,l.b).hit) { release(it); return true; }
    V dir=unit(l.b-l.a);
    float d=len(l.b-l.a);
    s.travel=clamp(s.travel+dir.y*gravity+k.ahead*4,-135,135);
    if (s.balance || (s.previous&game::IN_SLOW)) s.travel=k.ahead*24;
    s.along=clamp(s.along+s.travel/d,0,1);
    V q=onLine(l,s.along),p=s.balance?q:q+down*reach,normal{};
    s.launch=dir*s.travel;
    float ground=w.floor(p);
    if (p.y>ground) p.y=ground;
    if (len(w.solid(w.feet,p,radius,normal)-p)>2 || w.ray(hand,q).hit || !place(w,it,p)) {
        release(it); return true;
    }
    read<int16_t>(it,game::ITEM_ROT_Y)=int16_t(bearing(dir)/rad);
    if (s.balance) {
        // Walk 0 is the engine's own cycle. Its frame bounds come from
        // the active level, as do those of the quiet hang.
        uint8_t* animations=field<uint8_t*>(game::RVA_ANIMS_PTR);
        if (animations && fabsf(s.travel)>1 && read<int16_t>(animations,game::ANIM_STATE)==game::ST_WALK) {
            pose(it,game::ST_WALK,0);
            auto& frame=read<int16_t>(it,game::ITEM_FRAME);
            int count=1+read<int16_t>(animations,::tr1::ANIM_FRAME_END)-frame;
            if (count>0) frame=int16_t(frame+(++s.beats%count));
            if (s.travel<0) read<int16_t>(it,game::ITEM_ROT_Y)=int16_t(bearing(dir*-1)/rad);
        } else pose(it,game::ST_STOP,game::ANIM_STOP);
    } else want(w,moves::SlideLine,q);
    if ((s.along==1 && s.travel>0) || (s.along==0 && s.travel<0)) release(it);
    return true;
}
bool rescue(World& w,uint8_t* it) {
    if (!w.town || s.save || s.lastRescue || speed(it).y<100 || (s.previous&4096)) return false;
    float drop=w.feet.y-s.high;
    // Start the search early enough to allow even a full spool to fly.
    if (drop<4*metre || (drop<9*metre && w.floor(w.feet)-s.high<9*metre)) return false;
    s.lastRescue=5;
    V hand=w.feet-down*reach;
    Search q{hand,unit(facing(s.yaw)-down*1.2f),gear.range,true};
    Target t=q.best(w);
    for (int j=1;!t && j<4;++j) {
        Search testAim{hand,unit(facing(s.yaw+j*1.57079633f)-down*1.2f),gear.range,true};
        t=testAim.best(w);
    }
    if (!t) return false;
    s.save=true;
    fire(hand,unit(t.p-hand),t);
    return true;
}
