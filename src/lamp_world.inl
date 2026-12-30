// Floor and sight probes as in hook_world.inl. Always restore TestTriggers state.
struct Probes {
    int type=field<int>(game::RVA_HEIGHT_TYPE);
    uint16_t* trigger=field<uint16_t*>(game::RVA_TRIGGER_INDEX);
    ~Probes() {
        field<int>(game::RVA_HEIGHT_TYPE)=type;
        field<uint16_t*>(game::RVA_TRIGGER_INDEX)=trigger;
    }
};
inline int rooms() { return field<int16_t>(game::RVA_ROOM_COUNT); }
inline uint8_t* roomAt(int i) { return game::rooms()+size_t(i)*game::ROOM_SIZE; }
struct Space {
    int floor=game::NO_HEIGHT, roof=game::NO_HEIGHT;
    int16_t room=-1;
    uint8_t* sector=nullptr;
    bool open() const { return floor!=game::NO_HEIGHT && roof!=game::NO_HEIGHT && floor>roof; }
    bool fits(V3 p,float height) const { return open() && p.y<=floor+1 && p.y-height>=roof; }
};
Space probe(V3 p,int16_t room) {
    if (room<0 || room>=rooms()) return {};
    int x=int(floorf(p.x)),y=int(floorf(p.y)),z=int(floorf(p.z));
    auto* floorData=static_cast<uint8_t*>(reinterpret_cast<game::GetFloorFnT>(game::RVA_GET_FLOOR.at())(x,y,z,&room));
    if (!floorData || room<0 || room>=rooms()) return {};
    uint8_t* r=roomAt(room);
    int i=(x-read<int>(r,game::ROOM_X))>>10, j=(z-read<int>(r,game::ROOM_Z))>>10;
    if (i<0 || j<0 || i>=read<int16_t>(r,game::ROOM_NX) || j>=read<int16_t>(r,game::ROOM_NZ)) return {};
    int h=reinterpret_cast<game::GetHeightFnT>(game::RVA_GET_HEIGHT.at())(floorData,x,y,z);
    int c=reinterpret_cast<game::GetHeightFnT>(game::RVA_GET_CEILING.at())(floorData,x,y,z);
    return {h,c,room,floorData};
}
struct GameVector { int x,y,z; int16_t room,pad; };
using LOS=int (__fastcall*)(GameVector*,GameVector*);
bool sight(V3 a,V3 b,int16_t room) {
    GameVector p{int(a.x),int(a.y),int(a.z),room,0}, q{int(b.x),int(b.y),int(b.z),room,0};
    auto x=reinterpret_cast<LOS>(game::RVA_XLOS.at()), z=reinterpret_cast<LOS>(game::RVA_ZLOS.at());
    if (fabsf(b.x-a.x)>fabsf(b.z-a.z)) { auto t=x; x=z; z=t; }
    if (x(&p,&q)!=1 || z(&p,&q)!=1) return false;
    Space e=probe(b,q.room);
    if (!e.fits(b,0)) return false;
    q.room=e.room;
    return reinterpret_cast<LOS>(game::RVA_CLIP_TARGET.at())(&p,&q)!=0;
}
bool slope(uint8_t* floorData) {
    auto* data=field<uint16_t*>(game::RVA_FLOOR_DATA);
    unsigned k=read<uint16_t>(floorData,game::SECTOR_FD_INDEX);
    if (!data || !k) return false;
    for (int i=0;i<3;++i,k+=2) {
        int e=data[k],t=e&31;
        if (t==2) return data[k+1]!=0;
        if (e&32768 || (t!=1 && t!=3)) break;
    }
    return false;
}


// The same two dynamic slots in either engine. Never touch a light of its
// own, nor follow the dimmer of the separate chest torch.
void dynamic(){
    auto& count=field<int32_t>(game::RVA_DYN_COUNT);
    for(int i=0;i<2 && count>=0 && count<game::DYN_MAX;++i){
        auto* d=game::RVA_DYN_LIGHTS.at()+size_t(count++)*game::DYN_STRIDE;
        read<int32_t>(d,game::DYN_X)=int(s.flame.x);
        read<int32_t>(d,game::DYN_Y)=int(s.flame.y);
        read<int32_t>(d,game::DYN_Z)=int(s.flame.z);
        read<uint16_t>(d,game::DYN_FALLOFF)=uint16_t(s.range*(i?.46f:1.f));
        d[game::DYN_TYPE]=field<uint8_t>(game::RVA_DYN_TYPE);
        d[game::DYN_ON]=1;
        float gain=s.wick.strength()*(.96f+.04f*sinf(.72f*s.tick));
        d[game::DYN_R]=uint8_t(gain*(i?148+37*s.rest:59));
        d[game::DYN_G]=uint8_t(gain*(i?108:96));
        d[game::DYN_B]=uint8_t(gain*(i?81-29*s.rest:139));
    }
}
int flinch(uint8_t* it,int id,bool boss){
    if(!it || id<0 || id>=1024 || s.town || !s.tick || s.roomsAt!=game::rooms() ||
       read<int16_t>(it,game::ITEM_HITPOINTS)<=0 || !read<uint8_t*>(it,game::ITEM_CREATURE))return 0;
    auto& timer=s.startled[id];
    bool enter=false;
    if(raised() && s.tick>=timer.until && s.room>=0 && s.room<rooms()){
        auto point=position(it)-down*306;
        if(length(point-s.flame)<s.range){
            Probes keep;
            enter=sight(s.flame,point,s.room);
        }
    }
    return timer.stop(s.tick,enter)?(boss?2:1):0;
}
// Discover links once per flip. A found secret is always tested against
// live level counters (second game: the three individual dragon items).
struct Places {
    struct Secret {V3 p;int index;};
    Secret secrets[256];
    int switches[256],ns=0,nw=0,flip=-1;
    bool away[4096]{},used[1024]{};
} places;
void forget(){places.flip=-1;std::fill_n(places.used,1024,false);}
uint8_t* item(int i){return field<uint8_t*>(game::RVA_ITEMS_PTR)+size_t(i)*game::ITEM_STRIDE;}
void discover(){
    auto& p=places;
    p.ns=p.nw=0;p.flip=field<int>(game::RVA_FLIP_STATUS);
    bool door[1024]={},lever[1024]={};
    std::fill_n(p.away,4096,false);
    for(int h=0;h<rooms();++h){
        auto r=roomAt(h);
        int twin=read<int16_t>(r,game::ROOM_FLIPPED);
        if(twin>=0 && twin<rooms())p.away[twin]=true;
        int id=read<int16_t>(r,game::ROOM_ITEM_LIST);
        for(int k=0;k<1024 && id>=0 && id<1024;++k){
            auto it=item(id);
            int o=read<int16_t>(it,game::ITEM_OBJECT);
            if(o>=game::O_DOOR1 && o<=game::O_TRAPDOOR2)door[id]=true;
            if(eng::two() && o>=::tr2::O_SECRET1 && o<::tr2::O_SECRET1+3 && p.ns<256)
                p.secrets[p.ns++]={position(it),id};
            id=read<int16_t>(it,game::ITEM_NEXT_ITEM);
        }
    }
    auto fd=field<uint16_t*>(game::RVA_FLOOR_DATA);
    for(int h=0;fd && h<rooms();++h){
        if(p.away[h])continue;
        auto r=roomAt(h);
        auto sec=read<uint8_t*>(r,game::ROOM_SECTORS);
        int nx=read<int16_t>(r,game::ROOM_NX),nz=read<int16_t>(r,game::ROOM_NZ);
        if(!sec || nx<1 || nx>256 || nz<1 || nz>256)continue;
        for(int i=0;i<nx*nz;++i,sec+=game::SECTOR_STRIDE){
            int off=read<uint16_t>(sec,game::SECTOR_FD_INDEX);
            if(!off)continue;
            auto f=fd+off;
            for(int j=0;j<8;++j){
                int e=*f++,kind=e&31;
                if(kind>=1 && kind<=3)++f;
                else if(kind==4){
                    int type=(e>>8)&127,ref=-1;
                    ++f;
                    if(type>=2 && type<=4){
                        unsigned w=*f++;ref=w&1023;
                        if(w&32768)break;
                    }
                    for(int a=0;a<64;++a){
                        unsigned w=*f++;
                        int act=(w>>10)&31,val=w&1023;
                        if(act==1)w=*f++;
                        if(act==0 && type==2 && ref>=0 && door[val] && !lever[ref] && p.nw<256){
                            p.switches[p.nw++]=ref;lever[ref]=true;
                        }
                        if(act==10 && !eng::two() && val<16 && p.ns<256){
                            V3 q{float(read<int>(r,game::ROOM_X)+(i/nz)*1024+512),
                                 256.f*read<int8_t>(sec,game::SECTOR_FLOOR),
                                 float(read<int>(r,game::ROOM_Z)+(i%nz)*1024+512)};
                            p.secrets[p.ns++]={q,val};
                        }
                        if(w&32768)break;
                    }
                }else if(kind!=5 && kind!=6)break;
                if(e&32768)break;
            }
        }
    }
}
// As for a lever on the map, use the object's starting animation, not
// an assumed direction for a switch. A timed lever may already be back.
void switches(){
    if(places.flip!=field<int>(game::RVA_FLIP_STATUS))discover();
    auto anim=field<uint8_t*>(game::RVA_ANIMS_PTR);
    if(!anim)return;
    for(int k=0;k<places.nw;++k){
        int i=places.switches[k];
        if(places.used[i])continue;
        auto it=item(i);
        int id=read<int16_t>(it,game::ITEM_OBJECT);
        if(id<0 || id>=game::OBJECT_COUNT)continue;
        auto object=game::RVA_OBJECTS.at()+size_t(id)*game::OBJECT_STRIDE;
        int a=read<int16_t>(object,game::OBJECT_ANIM_INDEX);
        if(a>=0)places.used[i]=read<int16_t>(it,game::ITEM_STATE)!=read<int16_t>(anim+a*game::ANIM_STRIDE,game::ANIM_STATE);
    }
}
void trail(){
    auto& pic=s.pic;
    V3 target{};
    float best=6*metre;
    for(int i=0;i<places.ns;++i){
        auto a=places.secrets[i];
        if(eng::two()){
            if((read<uint16_t>(item(a.index),game::ITEM_FLAGS)&game::ITEM_STATUS_MASK)==game::ITEM_STATUS_MASK)continue;
        }else if(read<uint16_t>(game::RVA_PICKUP_STAT.at()-2,0)&(1<<a.index))continue;
        float d=length(a.p-s.feet);
        if(d<best && sight(s.flame,a.p-down*55,s.room)){best=d;target=a.p;}
    }
    if(best>=6*metre)return;
    auto v=target-s.feet;v.y=0;
    float run=length(v),yaw=atan2f(v.x,v.z);
    auto dir=kit::unit(v),across=cross(down,dir);
    for(int i=0;i<10;++i){
        float d=print_at(i,run);
        if(!d)break;
        V3 q=target-dir*d+across*(i%2?39.f:-39.f);
        auto b=probe(q-down*128,s.room);
        if(!b.open())break;
        q.y=b.floor-5.f;
        if(length(q-s.flame)>s.range-55 || length(q-target)>6*metre-55 || fabsf(q.y-target.y)>400)continue;
        pic.marks[pic.count++]=kit::move(q)*kit::ry(yaw)*kit::rx(1.5707963f);
    }
    pic.prints=pic.count;
}
// Clip the edge itself. Long pipes and the far side of a gap must go
// dark at the very same distance as a footprint.
void edge(V3 a,V3 b){
    if(s.pic.count>=32)return;
    V3 delta=b-a;
    float span=length(delta);
    if(span<4)return;
    V3 x=delta*(1/span);
    float t=dot(s.flame-a,x);
    V3 side=a+x*t-s.flame;
    float square=s.range*s.range-dot(side,side);
    if(square<=0)return;
    float w=sqrtf(square),lo=(std::max)(0.f,t-w),hi=(std::min)(span,t+w);
    if(hi-lo<4)return;
    V3 mid=a+x*((lo+hi)*.5f);
    auto z=unit(cross(x,fabsf(x.y)>.9f?V3{1,0,0}:down)),y=cross(z,x);
    Mat line={{{x.x,y.x,z.x},{x.y,y.y,z.y},{x.z,y.z,z.z}},mid};
    s.pic.marks[s.pic.count++]=line*kit::scale((hi-lo)*.5f,2.3f,2.3f);
}
void townEdge(float x,float y,float z,float bx,float by,float bz){
    edge(levelPoint({x,y,z}),levelPoint({bx,by,bz}));
}
void town(){
    if(link().doors)link().doors(townEdge);
    if(link().grips)link().grips(townEdge);
    struct Hold {float a[3],b[3],nx,nz;uint16_t kind,flags;float room;uint32_t owner,pad;};
    static_assert(sizeof(Hold)==48);
    size_t n=0,m=0;
    auto rows=static_cast<const Hold*>(city::section("HOLD",n));
    auto cells=static_cast<const uint32_t*>(city::section("HCEL",m));
    if(!rows || !cells || m<129*129*4) return;
    const int width=m>=65537*4 ? 256 : 128; // JOY grid
    auto c=cityPoint(s.flame);
    int u=int(c.x/4096),v=int(c.z/4096);
    for(int j=v-2;j<=v+2;++j)for(int i=u-2;i<=u+2;++i){
        if(i<0 || j<0 || i>=width || j>=width)continue;
        int k=j*width+i;
        for(unsigned at=cells[k];at<cells[k+1] && at<n/sizeof(Hold);++at){
            auto& h=rows[at];
            townEdge(h.a[0]+h.nx*6,h.a[1]+4,h.a[2]+h.nz*6,h.b[0]+h.nx*6,h.b[1]+4,h.b[2]+h.nz*6);
        }
    }
}
void clues(){
    trail();
    for(int k=0;k<places.nw;++k){
        auto it=item(places.switches[k]);
        V3 p=position(it)-down*521;
        if(length(p-s.flame)>s.range || !places.used[places.switches[k]])continue;
        p=p+unit(s.flame-p)*18;
        auto side=facing(read<int16_t>(it,game::ITEM_ROT_Y)*rad+1.5707963f)*92;
        edge(p-side,p+side);
        edge(p-down*66-side,p-down*66+side);
    }
    int x=int(floorf(s.flame.x/1024)),z=int(floorf(s.flame.z/1024));
    for(int i=x-3;i<=x+3;++i)for(int j=z-3;j<=z+3;++j){
        V3 p{i*1024.f+512,s.flame.y,j*1024.f+512};
        auto top=probe(p,s.room);
        if(!top.open() || top.floor-top.roof<400 || slope(top.sector))continue;
        p.y=float(top.floor);
        if(fabsf(p.y-s.flame.y)>s.range)continue;
        for(auto n:{V3{1,0,0},V3{-1,0,0},V3{0,0,1},V3{0,0,-1}}){
            V3 q=p+n*519-down*6;
            if(dot(s.flame-q,n)<0)continue;
            auto open=probe(q,top.room);
            if(!open.open() || open.floor<top.floor+256 || open.roof>top.floor-400)continue;
            if(!sight(s.flame,q,s.room))continue;
            auto side=cross(down,n)*462;
            edge(q-side,q+side);
        }
    }
}
void visitor(){
    if(quiet_underground() || !raised()){s.visitor=false;return;}
    if(s.visitor){
        auto dir=s.guest-s.feet;dir.y=0;
        if(length(dir)<s.range*.76f || length(dir)>s.range*1.3f || dot(unit(dir),facing(s.yaw))>.94f)s.visitor=false;
        return;
    }
    if(s.seen || s.wick.used<s.next)return;
    s.next+=157;
    float yaw=s.yaw+((s.tick&1)?.72f:-.72f);
    auto p=s.flame+facing(yaw)*(s.range*.94f);
    if(s.town){
        auto a=cityPoint(s.flame),b=cityPoint(p);
        float start[]={a.x,a.y,a.z},end[]={b.x,b.y,b.z};
        if(cityphys::ray(start,end,cityphys::SEE_FIXED).hit)return;
        auto floor=cityphys::under(b.x,b.y,b.z,40,54);
        if(floor.kind==cityphys::NOTHING)return;
        p.y=2560-floor.y;
    }else{
        auto floor=probe(p,s.room);
        if(!floor.open() || floor.floor-floor.roof<810 || !sight(s.flame,p,s.room))return;
        p.y=float(floor.floor);
    }
    if(fabsf(s.feet.y-p.y)>256)return;
    s.guest=p;s.visitor=s.seen=true;
    s.pic.stranger=kit::move(p)*kit::ry(yaw)*kit::scale(1,-1,1);
    sound.gust=true;
}
void hints(){
    s.pic.count=s.pic.prints=0;
    if(!raised() || rooms()<=0 || rooms()>game::MAX_ROOMS_SANITY || s.room<0 || s.room>=rooms()){s.visitor=false;return;}
    Probes keep;
    if(s.town)town();
    else if(field<uint8_t*>(game::RVA_ITEMS_PTR))clues();
    visitor();
}
