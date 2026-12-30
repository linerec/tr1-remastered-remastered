// Running line. The names on the platform and the reciprocal marks in the
// bore describe both the passage for feet and the overlap for the lens.
namespace {
struct TubeLink {
    int platform, station, stretch, number;
    V3 a,b;                         // station and stretch in their own metres
};
struct RunningLine {
    std::vector<TubeLink> links;
    std::vector<deep::Put> pieces;
    deep::TubeShelf shelf;
    std::wstring path;
    unsigned written=0;
    ULONGLONG retry=0;
    int down=0, link=-1;            // control steps since a train struck her; below 0 the picture comes back
    bool hit=false;                 // in this very step
    float dark=0;

    void store() {
        const unsigned bits=shelf.finds | (shelf.key?32:0) | (shelf.cabin?64:0) | (shelf.points?128:0);
        if (bits==written || path.empty() || GetTickCount64()<retry) return;
        const unsigned data[]={0x3152544b,bits,~bits};
        if (trmod::kept::write(path,data,sizeof data)) written=bits;
        else retry=GetTickCount64()+2500;
    }
    void load() {
        if (links.empty() || cfg_testing()) return;
        wchar_t root[MAX_PATH]={};
        const DWORD count=GetEnvironmentVariableW(L"LOCALAPPDATA",root,MAX_PATH);
        if (!count || count>=MAX_PATH-40) return;
        const std::wstring dir=std::wstring(root)+L"\\TRR";
        if (!CreateDirectoryW(dir.c_str(),nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS) return;
        path=dir+L"\\Kingsmere-Lantern.bin";
        std::vector<uint8_t> bytes;
        const auto found=trmod::kept::read(path,bytes,4096,[&](const auto& data) {
            unsigned record[3];
            if (data.size()!=sizeof record) return trmod::kept::Broken;
            memcpy(record,data.data(),sizeof record);
            if (record[0]!=0x3152544b) return trmod::kept::Later;
            if (record[1]>255 || record[1]!=~record[2]) return trmod::kept::Broken;
            written=record[1];
            return trmod::kept::Whole;
        });
        if (found==trmod::kept::NotOurs) path.clear();
        if (found!=trmod::kept::Good) return;
        shelf={written&31,bool(written&32),bool(written&64),bool(written&128)};
        for (const TubeLink& l:links) {
            if (l.number==2 && shelf.cabin) wild::restore(l.stretch,"tr_cabin",1);
            if (l.number==3 && shelf.points) wild::restore(l.stretch,"tr_shunt",1);
        }
    }
} tubes;

void open_tubes() {
    tubes=RunningLine();
    for (int j=0;j<deep::kRooms;++j) {
        const int id=deep_.rooms[j];
        if (id<0) continue;
        const auto& plan=*g.room[size_t(id)].plan;
        for (unsigned i=0;i<plan.uses[1];++i) {
            const auto& u=g.use[plan.uses[0]+i];
            if (strncmp(u.name,"neck_kt_",8) || u.name[9]!='#') continue;
            const int n=u.name[8]-'0';
            for (size_t k=0;k<g.room.size();++k) {
                const auto& r=g.room[k];
                if (!r.house || deep::tube_number(r.plan->name)!=n || !n) continue;
                const float x=u.p[0]>0 ? -32.f : 32.f;
                tubes.links.push_back({id,j,int(k),n,{u.p[0],u.p[1],u.p[2]},
                    {x,deep::tube_level(n,x)-.82f,u.name[10]=='1' ? -9.f : -19.f}});
            }
        }
    }
    tubes.load();
}
int in_bore() { return g.here<0 ? 0 : deep::tube_number(g.room[size_t(g.here)].plan->name); }
bool on_approach(int room,const V3& p) {
    if (fabsf(p.x)<31) return false;
    for (const auto& l:tubes.links)
        if (room==l.platform && fabsf(p.x-l.a.x)<13 && fabsf(p.y-l.a.y)<3 && fabsf(p.z-l.a.z)<2.8f) return true;
    return false;
}
int line_at(const TubeLink& l) {            // whose rails run on into this mouth
    const V3 a=outside(*g.room[size_t(l.platform)].house,l.a), m=deep_at(l.station,a.x,a.y,a.z);
    int line=deep::firstLine(l.station);
    for (int i=line;i<deep::lastLine(l.station);++i) if (fabsf(deep_.t.rail(i).p.z-m.z)<1) line=i;
    return line;
}
bool tube_hit() { return tubes.hit || tubes.down>0; }
// A train out on the line is as deadly as at a platform. A second to see it, a second of nothing, and the platform of the nearer station.
void step_tube(uint8_t* item) {
    constexpr int kDark=11, kBlack=27, kBack=24;
    constexpr float kBody=.24f;
    auto& s=tubes;
    auto& t=deep_.t;
    s.hit=false; s.dark=0;
    if (s.down>0) { ++s.down; s.dark=under::ease(float(s.down-kDark)/(kBlack-kDark)); return; }
    if (s.down<0) { ++s.down; s.dark=under::ease(float(-s.down)/kBack); }
    const int n=in_bore();
    if (!n || !deep_.on) return;
    const auto& house=*g.room[size_t(g.here)].house;
    const V3 p=inside(house,float(at<int32_t>(item,tr1::ITEM_POS_X))-kX0,kY0-float(at<int32_t>(item,tr1::ITEM_POS_Y)),float(at<int32_t>(item,tr1::ITEM_POS_Z))-kZ0);
    blow_braid(house,deep::tube_draught(t,n,{p.x,p.y,p.z}));
    const int bore=p.z>-14 ? 0 : 1;
    int near_=-1;
    for (int i=0;i<int(s.links.size());++i) {
        const TubeLink& l=s.links[size_t(i)];
        if (l.stretch!=g.here || fabsf(l.b.z-(bore ? -19.f : -9.f))>1) continue;
        if (near_<0 || fabsf(l.b.x-p.x)<fabsf(s.links[size_t(near_)].b.x-p.x)) near_=i;
    }
    if (near_>=0) if (const TubeLink& l=s.links[size_t(near_)]; fabsf(l.b.x-p.x)<14 && fabsf(l.b.z-p.z)<2.9f) {
        // Whoever waits there is seen from here: the station stands at the mouth, as survey() draws it.
        const V3 d{l.b.x-l.a.x,l.b.y-l.a.y,l.b.z-l.a.z};
        const float o[]={house.o[0]+M*(house.along[0]*d.x+house.along[1]*d.z),house.o[1]+M*d.y,house.o[2]+M*(house.along[1]*d.x-house.along[0]*d.z)};
        const V3 her=to_s(l.station,{p.x-d.x,p.y-d.y,p.z-d.z});
        t.room=l.station; t.her={her.x,her.y,her.z};
        t.bed=line_at(l);                                   // to them she is still down there, not safe and back
        crowd_deep(o,house.along);
        t.room=t.bed=-1;
    }
    const auto q=deep::in_tunnel(t,n,bore);
    constexpr float wide=deep::kCarWide*.5f+kBody;
    const float y=p.y-deep::tube_level(n,p.x);
    if (near_<0 || !q.there || fabsf(q.speed)<1 || fabsf(p.z-q.z)>wide || y<-1.6f || y>2.4f ||
        p.x<(std::min)(q.x,q.rear)-kBody || p.x>(std::max)(q.x,q.rear)+kBody) return;
    const float way=q.speed>0 ? 1.f : -1.f, far_=p.x*way>18 ? .15f : 1.f;           // not out of the stretch
    const V3 a=outside(house,{}), b=outside(house,{way*(fabsf(q.speed)*1.15f+2)*far_,0,p.z>q.z ? .6f : -.6f});
    if (!veh_rt::strike_lara(item,(b.x-a.x)*kTick,(b.z-a.z)*kTick,!god_mod.on)) return;
    log("rooms: struck in the tunnel %d at %.1f m",n,p.x);
    const V3 atHit=outside(house,p);
    fight::shock(outcry::Rail,atHit.x,atHit.z); // CRY
    s.hit=true;
    if (!god_mod.on) { s.down=1; s.link=near_; }
}
// In the black: she is taken to the platform by the cut of step_wild.
bool tube_back(uint8_t* item,wild::P feet,wild::Step& step) {
    if (tubes.down<50) return false;
    const TubeLink& l=tubes.links[size_t(tubes.link)];
    const auto& t=deep_.t;
    const V3 a=outside(*g.room[size_t(l.platform)].house,l.a), m=deep_at(l.station,a.x,a.y,a.z);
    const int line=line_at(l);
    const float side=t.rail(line).side;
    const V3 to=deep_out(l.station,t.beside(line,m.x-t.rail(line).p.x,side));
    veh_rt::raise_lara(item);
    tell(say("kd_struck"),6);
    step=wild::step(l.platform,{to.x,to.y,to.z},true);
    step.room=l.platform; step.reset=step.cut=true;
    step.move={feet,{to.x,to.y,to.z},street_yaw(deep_house(l.station),side>0 ? 0.f : kPi)-at<int16_t>(item,tr1::ITEM_ROT_Y)*kPi/32768};
    tubes.down=-24; tubes.dark=1; tubes.link=-1;
    return true;
}
bool take_tube(const Use& u) {
    if (!in_bore() || strncmp(u.name,"tr_",3)) return false;
    if (const char* key=tubes.shelf.take(u.name)) {
        if (!strcmp(key,"tr_clear")) wild::set("tr_shunt",1);
        if (!strcmp(key,"tr_open")) wild::set("tr_cabin",1);
        tell(say(key),3);
        tubes.store();
    }
    return true;
}

void tube_models(Shared& picture,int room) {
    for (const auto& p:tubes.pieces) {
        auto [q,fresh]=deep_.models.try_emplace(p.name,-1);
        if (fresh) q->second=roomgl::model(p.name);
        if (q->second<0) continue;
        roomgl::Extra e{};
        e.room=room; e.model=q->second;
        e.p[0]=p.p.x; e.p[1]=p.p.y; e.p[2]=p.p.z;
        const float cy=cosf(p.yaw*.5f), sy=sinf(p.yaw*.5f), cz=cosf(p.tilt*.5f), sz=sinf(p.tilt*.5f);
        e.q[0]=sy*sz; e.q[1]=sy*cz; e.q[2]=cy*sz; e.q[3]=cy*cz;
        e.scale=p.scale;
        e.step[0]=p.step.x; e.step[1]=p.step.y; e.step[2]=p.step.z;
        picture.extras.push_back(e);
    }
}
void dress_tubes(Shared& picture) {
    auto& t=deep_.t;
    if (g.toll>=0 && tubes.shelf.finds && g.room[size_t(g.toll)].live) {
        // The spare sill behind the telescope, side three of the octagon.
        tubes.pieces.clear();
        const auto show=[](const char* name,float x,float y,float z,float scale) {
            constexpr float c=.70710678f;
            tubes.pieces.push_back({name,{c*(2.35f+x-z),y,-2.7f+c*(x+z-2.35f)},-.25f*kPi,0,scale,{}});
        };
        show("line_shelf",0,.971f,0,1);
        constexpr const char* objects[]={"tr_find1","tr_find2","tr_find3","tr_find4","tr_find5"};
        constexpr float place[]={-.601f,-.272f,.047f,.29f,.568f}, size[]={.82f,.712f,.736f,.68f,.473f};
        for (int i=0;i<5;++i) if (tubes.shelf.finds&(1u<<i))
            show(objects[i],place[i],1.019f,.134f,size[i]);
        tube_models(picture,g.toll);
    }
    if (tubes.links.empty() || g.here<0 || t.aboard || t.tunnel) return;
    tubes.store();
    int n=in_bore(), room=n ? g.here : -1;
    for (const auto& l:tubes.links) {
        if (g.here!=l.platform && g.here!=l.stretch) continue;
        const bool from=g.here==l.platform;
        const auto& a=from?l.a:l.b;
        const auto& b=from?l.b:l.a;
        if (fabsf(g.lara.x-a.x)>10 || fabsf(g.lara.z-a.z)>2.88f || fabsf(g.lara.y-a.y)>3) continue;
        auto& here=picture.state[size_t(g.here)];
        auto& other=picture.state[size_t(from ? l.stretch : l.platform)];
        here.mouth=a.x; here.track=a.z;
        other.mouth=b.x; other.track=b.z;
        other.beside=g.here;
        other.delta[0]=a.x-b.x; other.delta[1]=a.y-b.y; other.delta[2]=a.z-b.z;
        room=l.stretch; n=l.number;
        if (t.room!=l.station) {
            tubes.pieces.clear();
            deep::dress(t,deep::Room(l.station),tubes.pieces);
            tube_models(picture,l.platform);
        }
        break;
    }
    if (!n) return;
    auto& state=picture.state[size_t(room)];
    deep::tube_mood(t,n,state.lamps,state.day);
    if (room==g.here) picture.platform.tunnel(t,room,n,{g.lara.x,g.lara.y,g.lara.z});
    g.room[size_t(room)].lamps=state.lamps;
    tubes.pieces.clear();
    deep::dress_tube(t,n,tubes.shelf,tubes.pieces);
    tube_models(picture,room);
}
void people_tube(std::vector<Person>& out) {
    if (in_bore()!=3 || !deep_.t.night()) return;
    const auto& house=*g.room[size_t(g.here)].house;
    constexpr float here[][3]={{-1.24f,-14.16f,1.71f},{.73f,-15.46f,-.42f},{1.72f,-13.41f,-2.15f},{-.56f,-12.89f,2.79f}};
    constexpr Act clip[]={ActInspectBoot,ActWatch,ActTalk,ActWarmCup};
    for (int i=0;i<4 && out.size()<kPeople;++i) {
        Person q{};
        q.look=uint16_t(people_look(i==2?"railway.m":"builder",8307+i*61));
        q.wears=people_wears(q.look,953+i*37);
        const V3 p=outside(house,{here[i][0],-.82f,here[i][1]});
        q.now.p[0]=p.x; q.now.p[1]=p.y; q.now.p[2]=p.z;
        q.now.yaw=street_yaw(house,here[i][2]); q.now.flags=kIndoors;
        q.before=q.now.act=uint8_t(clip[i]);
        q.now.since=float(std::fmod(deep_.t.clock+3.17*i,180.));
        q.was=q.now; q.was.since-=kTick;
        out.push_back(q);
    }
}
}
