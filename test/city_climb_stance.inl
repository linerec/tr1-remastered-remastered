// JOY climb. Optional pass with CLIMB_DETAIL_TEST and MOVES_OFFLINE.
// Link city_climb_rig, lara_moves and city_physics. Arguments are
// - city.trc report.csv lara_moves.bin.
namespace trmod::city::climb { float knee_angle(const Motion&,int,float&,float&,Point* =nullptr); }
namespace trmod::city {
const void* section(const char* tag,size_t& size) { return inspect::get(tag,size); }
}
namespace { namespace inspect {
bool fixed_probe(Point a,Point b,Contact& hit) {
    const float p[]={a.x,a.y,a.z}, q[]={b.x,b.y,b.z};
    const auto r=trmod::cityphys::ray(p,q,trmod::cityphys::SEE_FIXED);
    if (!r.hit) return false;
    hit={}; hit.at={r.at[0],r.at[1],r.at[2]}; hit.n={r.normal[0],r.normal[1],r.normal[2]};
    hit.matter=r.matter;
    if (r.kind==trmod::cityphys::BUILDING || r.kind==trmod::cityphys::WALL) finish_surface(hit);
    else hit.quality=hold(hit);
    if (!hit.quality && (r.kind==trmod::cityphys::PROP || r.kind==trmod::cityphys::WALL) &&
        hit.at.y>trmod::cityphys::ground(hit.at.x,hit.at.y-1200,hit.at.z)+1050) hit.quality=1;
    return true;
}
struct Census {
    int rows=0, before[3]={}, after[3]={}, oldFeet=0, newFeet=0, crossed=0;
    float shortest[3]={999,999,999};
    float angle[3]={}, span[3]={999,999,999}, miss=0;
    int wide[3]={}, lost=0;
    void record(const Motion& m,const Space& w) {
        ++rows;
        const auto& s=m.stance;
        const Point side={m.face.z,0,-m.face.x};
        const auto& pins=m.effort.plants;
        for (int i=0;i<2;++i) {
            const int bit=4<<i;
            Point old=pins.point[i+2];
            bool held=((pins.fixed|pins.support)&bit)!=0;
            if (m.move==Hang) {
                Point from=add(pins.hips,add(mul(side,i?70.f:-70.f),{0,i?-302.f:-322.f,0}));
                Contact q;
                if (w.probe(sub(from,mul(m.face,40)),add(from,mul(m.face,245)),q) &&
                    std::hypot(q.n.x,q.n.z)>=.78f && dot(q.n,m.face)<-.65f*std::hypot(q.n.x,q.n.z)) {
                    q.n=normalized({q.n.x,0,q.n.z});
                    old=add(q.at,mul(q.n,(std::max)(0.f,q.relief))); held=true;
                }
            }
            oldFeet+=held; newFeet+=bool(s.fixed&bit);
            if (held && !(s.fixed&bit)) ++lost;
            if ((s.fixed&bit) && dot(sub(s.sole[i],s.anchor),side)*(i?1:-1)<20) ++crossed;
            for (int j=0;j<3;++j) {
                const float sink=j==0?0.f:j==1?(m.move==Wall?38.f:31.f):61.6f;
                const Point lower{0,-sink,0};
                const float minimum=377*(j==0?.6f:.48f);
                if (held && size(sub(sub(old,mul(m.face,20)),add(pins.hips,lower)))<minimum) ++before[j];
                if (!(s.fixed&bit)) continue;
                const float d=size(sub(sub(s.sole[i],mul(m.face,37)),add(sub(sub(s.anchor,Point{0,s.low,0}),mul(m.face,s.depth)),lower)));
                shortest[j]=(std::min)(shortest[j],d);
                if (d<minimum) ++after[j];
            }
        }
        if (s.fixed) for (int j=0;j<3;++j) {
            const float yaw=knee_angle(m,j,span[j],miss);
            angle[j]=(std::max)(angle[j],yaw);
            wide[j]+=yaw>(j==0?20.f:24.f);
        }
    }
    void print(const char* name) const {
        printf("%s %d rows, feet %d to %d, short rest/gather/catch %d/%d/%d to %d/%d/%d. min %.1f/%.1f/%.1f crossed %d\n",
            name,rows,oldFeet,newFeet,before[0],before[1],before[2],after[0],after[1],after[2],
            shortest[0],shortest[1],shortest[2],crossed);
        printf("  rig span %.1f/%.1f/%.1f knee %.2f/%.2f/%.2f beyond %d/%d/%d lost %d ball error %.2f\n",
            span[0],span[1],span[2],angle[0],angle[1],angle[2],wide[0],wide[1],wide[2],lost,miss);
        check(!crossed && !after[0] && !after[1] && !after[2] && !lost,"stance limits");
        check(!wide[0] && !wide[1] && !wide[2] && span[0]>=377*.6f && span[1]>=377*.48f &&
              span[2]>=377*.48f && miss<1,"solved legs");
    }
};
}
int survey(const char* path,const char* report,const char* bank) {
    using namespace inspect;
    std::string why;
    FILE* motion=nullptr;
    if (fopen_s(&motion,bank,"rb") || !trmod::moves::detail::bank().read(motion)) return 1;
    fclose(motion);
    if (!cityfile.load(std::wstring(path,path+strlen(path)).c_str(),why) || !trmod::cityphys::load(get,why)) return 2;
    const auto began=std::chrono::steady_clock::now();
    trmod::city::grain::load(cityfile); fronts(get);
    using namespace trmod::city::grain;
    size_t bytes=sizeof(reliefFirst)+sizeof(Link)*reliefLinks.capacity()+fittings.capacity()*sizeof(fittings[0]);
    size_t patches=0;
    for (const auto& v:fittings) { bytes+=sizeof(Relief)*v.capacity(); patches+=v.size(); }
    printf("grain with details %.3f s, %zu patches, %.2f MB additional\n",
        std::chrono::duration<double>(std::chrono::steady_clock::now()-began).count(),patches,bytes/1e6);
    Space w;
    w.probe=fixed_probe;
    size_t n,c;
    auto rows=get("HOLD",n); auto index=get("HCEL",c);
    if (!w.table.bind(rows,n,index,c)) return 3;
    Table extra;
    rows=get("WGRP",n); index=get("WGCL",c);
    if (rows && !extra.bind(rows,n,index,c)) return 3;
    FILE* file=nullptr;
    if (fopen_s(&file,report,"w")) return 4;
    size_t np,nt;
    const auto* names=cityfile.get<char>("PNAM",np);
    const auto* things=cityfile.get<trmod::city::Thing>("THNG",nt);
    std::vector<const char*> labels;
    for (size_t i=0;i<np;) {
        const auto* end=static_cast<const char*>(std::memchr(names+i,0,np-i));
        if (!end) break;
        labels.push_back(names+i);
        i=size_t(end-names)+1;
    }
    const auto kind=[&](int id) {
        if (id<=0) return id<0?"chunk":"module";
        size_t k=size_t(id)<nt ? things[id].mesh-cityfile.first_prop : labels.size();
        return k<labels.size()?labels[k]:"prop";
    };
    fprintf(file,"table,row,x,y,z,depth,source,object,hand_x,hand_z,hand_depth,hand_source,hand_object,reason\n");
    Census ledge,wall,pipe,ladder;
    int clips=0,left=0,deep=0,hands=0,samples=0,open=0,ordinary=0,ordinaryBefore=0;
    for (int i=0;i<w.table.count+extra.count;++i) {
        Hold h;
        const bool more=i>=w.table.count;
        const int row=more ? i-w.table.count : i;
        if (!(more ? extra : w.table).read(row,h) || (h.kind!=Ledge && h.kind!=Pipe && h.kind!=Ladder)) continue;
        const Point normal{h.nx,0,h.nz};
        const Point mid=mul(add(h.a,h.b),.5f);
        Motion m;
        m.grip={h,mid,normal,i}; m.face=mul(normal,-1); m.move=h.kind==Ledge?Hang:Clinging;
        m.p=add(add(mid,mul(normal,101)),{0,-870,0}); m.targets(); m.fit(w);
        if (m.move==Clinging) { (h.kind==Pipe ? pipe : ladder).record(m,w); continue; }
        ledge.record(m,w);
        Tick t; t.run=t.key.action=true; t.face=m.face;
        Motion stone;
        stone.face=m.face; stone.p=add(add(mid,mul(normal,125)),{0,-700,0});
        if (stone.take_wall(w,t)) { stone.fit(w); wall.record(stone,w); }
        bool was=false,now=false,over=false,palm=false;
        const int steps=(std::max)(2,int(std::ceil(size(sub(h.b,h.a))/145)));
        Point at=mid,palmAt=mid; float worst=-500,hot=-500; int source=0,handSource=0;
        for (int j=0;j<=steps;++j) {
            m.grip.at=add(h.a,mul(sub(h.b,h.a),float(j)/steps)); m.targets(); m.stance={}; m.fit(w);
            const auto& s=m.stance; ++samples;
            // Clearance envelope from the grip plane to the front of
            // the 60-unit shoulder volume with four units for cloth.
            const float need=s.chest+64;
            was|=need>101; now|=need>s.depth+.1f;
            over|=s.chest>152 || s.knee>152;
            palm|=s.palm>22;
            if ((std::max)(s.chest,s.knee)>worst) {
                at=m.grip.at; worst=(std::max)(s.chest,s.knee); source=s.source;
            }
            if (s.palm>hot) { hot=s.palm; palmAt=m.grip.at; handSource=s.handSource; }
        }
        clips+=was; left+=now; deep+=over; hands+=palm;
        if (!over && !palm) { ordinary+=now; ordinaryBefore+=was; }
        if (over || palm || now) {
            ++open;
            fprintf(file,"%s,%d,%.1f,%.1f,%.1f,%.1f,%d,%s,%.1f,%.1f,%.1f,%d,%s,%s%s%s\n",
                more?"WGRP":"HOLD",row,at.x,at.y,at.z,worst,source,kind(source),palmAt.x,palmAt.z,hot,handSource,kind(handSource),
                over?"deep ":"",palm?"hands ":"",now?"body":"");
        }
    }
    fclose(file);
    ledge.print("Ledge"); wall.print("Wall"); pipe.print("Pipe"); ladder.print("Ladder");
    printf("%d samples, trunk intersections by row %d -> %d, deep %d, hands %d, listed %d\n",
           samples,clips,left,deep,hands,open);
    printf("Within reach with open hand strip %d -> %d\n",ordinaryBefore,ordinary);
    check(!ordinary && left<clips && ledge.rows>30000,"all ledges");
    const int initial=allocations;
    const auto start=std::chrono::steady_clock::now();
    Hold h; w.table.read(3501,h);
    const Point mid=mul(add(h.a,h.b),.5f);
    const Point axis=normalized(sub(h.b,h.a));
    Motion m;
    m.face={-h.nx,0,-h.nz};
    m.move=Hang; m.grip={h,mid,{h.nx,0,h.nz}};
    float jump=0,slip=0,stride=0;
    for (int j=0;j<4096;++j) {
        const auto prior=m.stance;
        m.grip.at=add(mid,mul(axis,(std::abs(j%320-160)-80)*9.f));
        m.targets(); m.fit(w);
        const auto& s=m.stance;
        if (j) jump=(std::max)(jump,std::fabs(prior.depth-s.depth));
        for (int k=0;k<2;++k) if (prior.fixed&s.fixed&(4<<k)) {
            const float d=size(sub(prior.sole[k],s.sole[k]));
            stride=(std::max)(stride,d);
            if (!prior.step[k] && !s.step[k]) slip=(std::max)(slip,d);
        }
    }
    const double us=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count()/4096;
    Point priorLeg[7]={};
    float fastest=0, shortest=999, error=0;
    for (int j=0;j<320;++j) {
        m.grip.at=add(mid,mul(axis,(std::abs(j-160)-80)*9.f));
        m.targets(); m.fit(w);
        Point leg[7];
        knee_angle(m,0,shortest,error,leg);
        for (int k=0;k<7;++k) {
            if (j) fastest=(std::max)(fastest,size(sub(leg[k],priorLeg[k])));
            priorLeg[k]=leg[k];
        }
    }
    printf("3501 shimmy, max solved leg travel %.2f per tick, min chord %.2f, held boot error %.2f\n",
        fastest,shortest,error);
    check(shortest>=377*.6f && fastest<85 && error<1,"solved shimmy");
    check(allocations==initial && jump<=24.1f && slip<.1f && stride<80,"continuous and warm");
    printf("3501 shift per tick <= %.2f, plant slip %.3f, stepping boot <= %.2f, %.2f us/fit, %d new, %d failures\n",
        jump,slip,stride,us,allocations-initial,issues);
    trmod::cityphys::close();
    return issues!=0;
}
}
