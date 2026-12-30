// All game queries are control-thread only. Save both pieces of state
// overwritten by GetHeight, including on the camera path.
namespace game=both;
template<class T> T& read(uint8_t* p, size_t off) { return *reinterpret_cast<T*>(p+off); }
template<class T> T& field(eng::Rva address) { return read<T>(address.at(),0); }
struct Probes {
    int type=field<int>(game::RVA_HEIGHT_TYPE);
    uint16_t* trigger=field<uint16_t*>(game::RVA_TRIGGER_INDEX);
    ~Probes() {
        field<int>(game::RVA_HEIGHT_TYPE)=type;
        field<uint16_t*>(game::RVA_TRIGGER_INDEX)=trigger;
    }
};
inline V cityPoint(V p) { return {p.x+180*1024,2560-p.y,p.z-488*1024}; }
inline V levelPoint(V p) { return {p.x-180*1024,2560-p.y,p.z+488*1024}; }
inline V vec(const float* p) { return {p[0],p[1],p[2]}; }
inline V flip(V p) { return {p.x,-p.y,p.z}; }
inline int rooms() { return field<int16_t>(game::RVA_ROOM_COUNT); }
inline uint8_t* roomAt(int i) { return game::rooms()+size_t(i)*game::ROOM_SIZE; }
struct Space {
    int floor=game::NO_HEIGHT, roof=game::NO_HEIGHT;
    int16_t room=-1;
    uint8_t* sector=nullptr;
    bool open() const { return floor!=game::NO_HEIGHT && roof!=game::NO_HEIGHT && floor>roof; }
    bool fits(V p,float height) const { return open() && p.y<=floor+1 && p.y-height>=roof; }
};
Space probe(V p,int16_t room) {
    if (room<0 || room>=rooms()) return {};
    int x=int(floorf(p.x)),y=int(floorf(p.y)),z=int(floorf(p.z));
    auto* s=static_cast<uint8_t*>(reinterpret_cast<game::GetFloorFnT>(game::RVA_GET_FLOOR.at())(x,y,z,&room));
    if (!s || room<0 || room>=rooms()) return {};
    uint8_t* r=roomAt(room);
    int i=(x-read<int>(r,game::ROOM_X))>>10, j=(z-read<int>(r,game::ROOM_Z))>>10;
    if (i<0 || j<0 || i>=read<int16_t>(r,game::ROOM_NX) || j>=read<int16_t>(r,game::ROOM_NZ)) return {};
    int h=reinterpret_cast<game::GetHeightFnT>(game::RVA_GET_HEIGHT.at())(s,x,y,z);
    int c=reinterpret_cast<game::GetHeightFnT>(game::RVA_GET_CEILING.at())(s,x,y,z);
    return {h,c,room,s};
}
struct Hold {
    float a[3],b[3],nx,nz;
    uint16_t kind,flags;
    float room;
    uint32_t owner,pad;
};
static_assert(sizeof(Hold)==48,"HOLD");
void holds(V p,Search& out) {
    size_t n=0,m=0;
    auto* rows=static_cast<const Hold*>(city::section("HOLD",n));
    auto* cell=static_cast<const uint32_t*>(city::section("HCEL",m));
    if (!rows || !cell || m<129*129*4) return;
    const int width=m>=65537*4 ? 256 : 128; // JOY grid
    float low,high;
    city::wild::limits(low,high);
    int d=int(out.range/4096)+2, x=int(p.x/4096), z=int(p.z/4096);
    for (int j=z-d;j<=z+d;++j) for (int i=x-d;i<=x+d;++i) {
        if (i<0 || j<0 || i>=width || j>=width) continue;
        int c=j*width+i;
        for (uint32_t k=cell[c];k<cell[c+1] && k<n/sizeof(Hold);++k) {
            const Hold& h=rows[k];
            if (lo(h.a[1],h.b[1])>high || hi(h.a[1],h.b[1])<low) continue;
            if (city::wild::limited() ? !city::wild::hookable(h.kind) : !(h.flags&1) && h.kind!=3 && h.kind!=6) continue;
            V norm{h.nx,0,h.nz}, pad=norm*8-down*8;
            out({levelPoint(vec(h.a))+pad,levelPoint(vec(h.b))+pad,norm,
                 h.flags&16 ? cityphys::STEEL : cityphys::STONE,int(k),0,(h.flags&3)==1});
        }
    }
}
void facade(void* context,float x,float z,float u,float v,float y,float nx,float nz,int mat,int id,bool top) {
    V n{nx,0,nz}, pad=n*9-down*9;
    (*static_cast<Search*>(context))({levelPoint({x,y,z})+pad,levelPoint({u,y,v})+pad,n,mat,id,0,top});
}
struct GameVector { int x,y,z; int16_t room,pad; };
using LOS=int (__fastcall*)(GameVector*,GameVector*);
bool sight(V a,V b,int16_t room) {
    GameVector p{int(a.x),int(a.y),int(a.z),room,0}, q{int(b.x),int(b.y),int(b.z),room,0};
    auto x=reinterpret_cast<LOS>(game::RVA_XLOS.at()), z=reinterpret_cast<LOS>(game::RVA_ZLOS.at());
    if (fabsf(b.x-a.x)>fabsf(b.z-a.z)) { auto t=x; x=z; z=t; }
    if (x(&p,&q)!=1 || z(&p,&q)!=1) return false;
    Space e=probe(b,q.room);
    if (!e.fits(b,0)) return false;
    q.room=e.room;
    return reinterpret_cast<LOS>(game::RVA_CLIP_TARGET.at())(&p,&q)!=0;
}
bool slope(uint8_t* s) {
    auto* data=field<uint16_t*>(game::RVA_FLOOR_DATA);
    unsigned k=read<uint16_t>(s,game::SECTOR_FD_INDEX);
    if (!data || !k) return false;
    for (int i=0;i<3;++i,k+=2) {
        int e=data[k],t=e&31;
        if (t==2) return data[k+1]!=0;
        if (e&32768 || (t!=1 && t!=3)) break;
    }
    return false;
}

struct World {
    V feet;
    int16_t room;
    bool town;
    bool dormant(int h) const;
    bool forbidden(V a,V b,int16_t r) const;
    void fixtures(Search& out) const;
    Hit ray(V a,V b) const {
        if (town) {
            float p[3],q[3]; cityPoint(a).put(p); cityPoint(b).put(q);
            auto h=cityphys::ray(p,q,cityphys::SEE_FIXED);
            if (h.hit) return {true,levelPoint(vec(h.at)),flip(vec(h.normal)),h.matter,
                               h.kind==cityphys::BUILDING && h.index<-1 ? h.index : -1};
            return {};
        }
        bool reverse=len(feet-b)<len(feet-a);
        V start=reverse?b:a, end=reverse?a:b;
        Space f=probe(start,room);
        if (!f.fits(start,0)) return {true,start,{},cityphys::STONE};
        if (sight(start,end,f.room) && !forbidden(start,end,f.room)) return {};
        V good=start,bad=end;
        for (int i=0;i<12;++i) {
            V m=mix(good,bad,.5f);
            if (sight(start,m,f.room) && !forbidden(start,m,f.room)) good=m; else bad=m;
        }
        return {true,good,unit(good-bad),cityphys::STONE};
    }
    bool valid(V hand,Target t) const {
        if (town) return !ray(hand,t.p).hit;
        if (!sight(hand,t.p,room) || forbidden(hand,t.p,room)) return false;
        if (t.edge.pull) return true;
        // Probe back across the lip in its own room. An overlapping room
        // above or below may have offered a perfectly aligned false edge.
        V inward=t.p-t.edge.normal*140;
        Space top=probe(inward,int16_t(t.edge.id));
        if (!top.open() || fabsf(float(top.floor)-t.p.y)>32 || slope(top.sector)) return false;
        Space outside=probe(t.p,int16_t(t.edge.id));
        if (!outside.open() || outside.floor<top.floor+256 || forbidden(t.p,inward,top.room)) return false;
        return sight(t.p,inward,outside.room);
    }
    float floor(V p) const {
        if (!town) return float(probe(p-down*96,room).floor);
        V c=cityPoint(p);
        return 2560-cityphys::under(c.x,c.y,c.z,96,36).y;
    }
    V solid(V a,V p,float r,V& normal) const {
        if (town) {
            cityphys::Walk w;
            cityPoint(a).put(w.from); cityPoint(p).put(w.to);
            w.radius=r; w.height=762; w.who=-1; w.climb=1;
            auto s=cityphys::slide(w);
            normal=flip(vec(s.normal));
            if (s.stuck || s.over<w.to[1]+762 || s.on>w.to[1]+1) {
                normal=unit(a-p); return a;
            }
            V q=levelPoint(vec(s.pos));
            if (q.z<488*1024 || q.z>=1512*1024 || q.x<-180*1024 || q.x>=844*1024) { normal=unit(a-p); return a; }
            return q;
        }
        auto fits=[&](V q) {
            for (int i=0;i<5;++i) {
                V offset{i==1?r:i==2?-r:0,0,i==3?r:i==4?-r:0};
                if (!probe(q+offset-down*380,room).fits(q,762)) return false;
            }
            return !forbidden(a-down*380,q-down*380,room);
        };
        if (fits(p)) return p;
        V q=a;
        for (V axis : {down,V{1,0,0},V{0,0,1}}) {
            float d=dot(p-a,axis);
            if (!d) continue;
            V at=q+axis*d;
            if (fits(at)) q=at; else normal=axis*(d<0?1.f:-1.f);
        }
        return q;
    }
    // Intersect nearby room grids with the search box. GetHeight sees
    // moving block floors, doors and flip changes on this very tick.
    void edges(V from,Search& out) {
        if (town) {
            V c=cityPoint(from);
            if (city::wild::limited()) {
                // Only a marked grip or a work, including its sides and underside.
                holds(c,out);
                city::wild::cables(&out,[](void* context,city::wild::P a,city::wild::P b,int id) {
                    (*static_cast<Search*>(context))({levelPoint({a.x,a.y,a.z}),levelPoint({b.x,b.y,b.z}),{},cityphys::STEEL,id,0,false});
                });
                const auto h=ray(from,from+out.dir*out.range);
                if (h.hit && h.work<-1) {
                    const V p=h.p+h.n*9;
                    out({p,p,h.n,h.matter,h.work,0,false});
                }
                for (const auto& box:city::wild::boxes()) for (int i=0;i<box.n;++i) {
                    const int j=(i+1)%box.n;
                    facade(&out,box.x[i],box.z[i],box.x[j],box.z[j],box.high,box.nx[i],box.nz[i],box.matter,box.index,true);
                }
                return;
            }
            if (city::wild::here() && out.dir.y<-.05f)
                out.vault(ray(from,from+out.dir*out.range));
            cityphys::hook_edges(c.x,c.y,c.z,out.range,&out,facade);
            holds(c,out); fixtures(out);
            return;
        }
        fixtures(out);
        float d=out.range+1024;
        for (int h=0;h<rooms();++h) {
            if (dormant(h)) continue;
            uint8_t* r=roomAt(h);
            int x=read<int>(r,game::ROOM_X), z=read<int>(r,game::ROOM_Z);
            int nx=read<int16_t>(r,game::ROOM_NX), nz=read<int16_t>(r,game::ROOM_NZ);
            if (nx<1 || nz<1 || nx>256 || nz>256 || !read<uint8_t*>(r,game::ROOM_SECTORS)) continue;
            if (x>from.x+d || z>from.z+d || x+nx*1024<from.x-d || z+nz*1024<from.z-d) continue;
            int x0=int(hi(0,(from.x-d-x)/1024)), z0=int(hi(0,(from.z-d-z)/1024));
            for (int i=x0;i<nx && x+i*1024<from.x+d;++i)
            for (int j=z0;j<nz && z+j*1024<from.z+d;++j) {
                V p{float(x+i*1024+512),from.y,float(z+j*1024+512)};
                Space s=probe(p,int16_t(h));
                if (!s.open() || s.room!=h || s.floor-s.roof<400 || slope(s.sector)) continue;
                p.y=float(s.floor);
                if (fabsf(p.y-from.y)>d) continue;
                for (V n : {V{1,0,0},V{-1,0,0},V{0,0,1},V{0,0,-1}}) {
                    V b=p+n*522-down*10;
                    if (dot(from-b,n)<0) continue;
                    Space t=probe(b,s.room);
                    if (!t.open() || t.floor<p.y+256 || t.roof>p.y-400) continue;
                    if (forbidden(b,p-down*10,t.room)) continue;
                    V v=cross(down,n)*412;
                    out({b-v,b+v,n,cityphys::STONE,h,0,s.floor-s.roof>=800});
                }
            }
        }
    }
};
