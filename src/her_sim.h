// Offline, 30 Hz. Include src on the search path. Link city_physics.cpp and
// city_climb.cpp (-DCITY_CLIMB_TEST). After physics load: World world;
// world.bind(section, &file); Body b; b.p = start; b.tick(world, keys);
// City coordinates (y up), fall positive down. No physics step or live traffic.
#pragma once
#include "city_climb.h"
#include "city_grain.h"
#include "deck.h"
#include "foot_search.h"
#include "tide.h" // JOY flats
#if defined(HER_STRIDE)
#include "stride_core.h"
#if __has_include("stride_path.inl")
#include "stride_path.inl"
#define HER_GUIDE
#endif
#endif

#if defined(HER_OVER)
#include "over.h" // JOY over, share deck clearance with control
#endif

namespace trmod::her {
namespace cp = cityphys;
namespace cl = city::climb;
using P = cl::Point;
constexpr float run = 47, walk = 26, dash = 1.6f*run, launch = -104, gravity = 6;
constexpr float step = foot::kProp, leap = foot::kLeap, water = foot::kWaterY;
struct Keys {
    float x = 0, z = 0;                 // world direction; zero for a jump on the spot
    bool jump = false, action = false, slow = false, dash = false, roll = false, wet = false;
    int side = 0, up = 1;                // when held
    bool classic = false, back = false;
    int turn = 0;
};
inline bool clear(P a, P b) {
    const float f[]{a.x,a.y,a.z}, t[]{b.x,b.y,b.z};
    return !cp::ray(f,t,cp::SEE_FIXED).hit;
}
inline bool room(P p,float h) { return cp::space(p.x,p.y,p.z,h,94); }
inline bool support(P p) {
#ifdef HER_TOYS
    if (toys::carries(p.x,p.y,p.z)) return true;
#endif
    return std::fabs(cp::under(p.x,p.y,p.z,4,12).y-p.y)<=24;
}
inline bool probe(P a,P b,cl::Contact& c) {
    const float f[]{a.x,a.y,a.z}, t[]{b.x,b.y,b.z};
    const auto r = cp::ray(f,t,cp::SEE_FIXED);
    if (!r.hit) return false;
    c = {};
    c.at = {r.at[0],r.at[1],r.at[2]};
    c.n = {r.normal[0],r.normal[1],r.normal[2]};
    c.matter = r.matter;
    if (r.kind==cp::BUILDING || r.kind==cp::WALL) cl::finish_surface(c);
    else c.quality = cl::hold(c);
    if (!c.quality && (r.kind==cp::PROP || r.kind==cp::WALL) &&
        c.at.y>cp::ground(c.at.x,c.at.y-1200,c.at.z)+1050) c.quality = 1;
    return true;
}

// The same triangles and 48-unit grid as the parked cars in city_tops.
struct World {
    cl::Table table;
    struct Car { int row, mesh, next; P p; float scale, sn, cs; };
    std::vector<Car> cars;
    std::vector<Deck> decks;
    std::vector<int> first;
    void bind(cp::Section get,const city::File* file = nullptr) {
        size_t n, m;
        table = {};
        const void* rows = get("HOLD",n);
        const void* cells = get("HCEL",m);
        if (rows) table.bind(rows,n,cells,m);
        cl::fronts(get);
        cars.clear(); decks.clear(); first.clear();
        if (!file) return;
        city::grain::load(*file);
        size_t parts,nt,nm,nv,ni;
        const auto* part = file->get<uint32_t>("CARP",parts);
        const auto* things = file->get<city::Thing>("THNG",nt);
        const auto* meshes = file->get<city::Mesh>("MESH",nm);
        const auto* vertex = file->get<city::Vertex>("VERT",nv);
        const auto* ix = file->get<uint32_t>("INDX",ni);
        first.assign(city::grain::across*city::grain::across,-1); // JOY grid
        decks.resize(nm);
        for (size_t i=0;i+7<parts;i+=8) {
            size_t kind = size_t(file->first_prop)+part[i];
            if (kind>=nm || !decks[kind].empty()) continue;
            const auto& shape = meshes[kind];
            const auto corner = [&](unsigned j,int a) {
                return vertex[shape.base+ix[shape.first[0]+j]].p[a]*shape.scale;
            };
            float x0=1e9f,x1=-1e9f,z0=x0,z1=x1;
            for (unsigned j=0;j<shape.count[0];++j) {
                x0=(std::min)(x0,corner(j,0)); x1=(std::max)(x1,corner(j,0));
                z0=(std::min)(z0,corner(j,2)); z1=(std::max)(z1,corner(j,2));
            }
            Deck& d = decks[kind];
            if (x1-x0<160 || z1-z0<160 || !d.begin(x0,x1,z0,z1)) continue;
            for (unsigned j=0;j+2<shape.count[0];j+=3) {
                float p[3][3];
                for (int k=0;k<3;k++) for (int a=0;a<3;a++) p[k][a]=corner(j+k,a);
                d.add(p[0],p[1],p[2]);
            }
            d.done();
        }
        for (size_t i=0;i<nt;i++) {
            const auto& t = things[i];
            if (decks[t.mesh].empty() || !t.scale) continue;
            const float yaw = -float(t.yaw)*(6.2831853f/65536);
            int& head = first[city::grain::block(t.p[2])*city::grain::across+city::grain::block(t.p[0])];
            cars.push_back({int(i),t.mesh,head,{t.p[0],t.p[1],t.p[2]},t.scale/4096.f,std::sin(yaw),std::cos(yaw)});
            head = int(cars.size())-1;
        }
    }
    float floor(P p,bool air,bool perched,cp::Walk& w,bool& car) const {
        float best = cp::ground(p.x,p.y,p.z);
        const float climb = air ? leap : step;
        cp::treads(p.x,p.y,p.z,climb,best);
        int skip[32],n=0;
        car=false;
        if (!cars.empty()) {
            const int u=city::grain::block(p.x),v=city::grain::block(p.z);
            for (int j=(std::max)(v-1,0);j<=v+1 && j<city::grain::across;++j)
            for (int i=(std::max)(u-1,0);i<=u+1 && i<city::grain::across;++i)
            for (int k=first[j*city::grain::across+i];k>=0 && n<32;k=cars[k].next) {
                const Car& c=cars[k];
                float dx=p.x-c.p.x,dz=p.z-c.p.z;
                if (dx*dx+dz*dz>9000000) continue;
                skip[n++]=c.row;
                const Deck& d=decks[c.mesh];
                float x=(dx*c.cs-dz*c.sn)/c.scale,z=-(dz*c.cs+dx*c.sn)/c.scale;
                const float h=d.at(x,z),top=c.p.y+h*c.scale;
                const float rim=c.p.y+c.scale*d.at((std::min)((std::max)(x,d.x0+90),d.x0+d.nx*d.cell-90),
                                                   (std::min)((std::max)(z,d.z0+90),d.z0+d.nz*d.cell-90));
                if (h>150 && top<=p.y+(perched&&!air ? 250.f:climb) && top>best) { best=top; car=true; }
                if (w.passes<8 && ((h>150 && top<=p.y+climb) || (rim>0 && rim<=p.y+climb))) w.pass[w.passes++]=c.row;
            }
        }
        auto s=cp::over(p.x,p.y,p.z,climb,40,skip,n);
        if (s.kind!=cp::NOTHING && s.y>best) { best=s.y; car=false; }
        cl::Grip g;
        if ((!air && cl::surface(table,p,50,90,g,false)) || cl::surface(table,p,air?120.f:75.f,320,g,true))
            best=(std::max)(best,g.at.y);
        return std::round(best);
    }
};

// Ground travel from the two measured strides. The old pad waits for a foot
// on release. Use the same cadence when steering bots with the original gait.
struct Gait {
    int moving=0, wait=0, brake=0, hop=0, turn=0, rest=0, crouch=0;
    bool right=false, forward=false, pressed=false;
    float pace(const Keys& k,bool wants,float& fall,bool& air) {
        const bool edge=k.jump && !pressed;
        pressed=k.jump;
        if (rest>0) { --rest; return 0; }
        if (edge && !brake && !wait && !crouch && !hop) {
            if (moving>14) { air=true; fall=launch+gravity; moving=0; return k.dash?dash:run; }
            forward=wants;
            crouch=wants?12:15;
            moving=0;
        }
        if (crouch) {
            if (--crouch==0) { air=true; fall=forward?-94.f:launch; return forward?50.f:2.f; }
            return crouch<=3 && forward?99.f:0.f;
        }
        if (moving && !wants) {
            int phase=(std::max)(0,moving-14)%22;
            right=phase>=6 && phase<17;
            wait=right?(phase<12?13-phase:0):(phase>=17?26-phase:(std::max)(0,4-phase));
            brake=16;
            moving=0;
        }
        if (wait) { --wait; return run; }
        if (brake) {
            if (brake==1 && k.back) rest=1;
            const int i=16-brake--;
            return right?(std::max)(0.f,44.f-3*i):std::floor(47.f*(15-i)/15);
        }
        if (k.classic && k.back && !hop) hop=29;
        if (hop) {
            const int i=29-hop--;
            if (i<10) return -std::floor(4.65f*i);
            if (i<=22) return -42;
            return -(std::max)(0.f,std::floor(42.f*(27-i)/5));
        }
        if (!wants) return 0;
        ++moving;
        if (k.slow) return walk;
        if (k.dash) return dash;
        return (std::min)(run,std::floor(23.95f+1.77f*(moving-1)));
    }
};

#if defined(HER_OVER)
namespace ov = city::over;
inline const World* activeWorld=nullptr; // same single control thread as cityphys
template<class T> auto markCar(T& t,int) -> decltype(t.bonnet=true,void()) { t.bonnet=true; }
template<class T> void markCar(T&,long) {} // earlier cores use smooth
inline P approach; // JOY over
inline ov::World obstacles() {
    ov::World w{};
    w.ray=[](P a,P b,ov::Face& h) {
        const float f[]={a.x,a.y,a.z}, t[]={b.x,b.y,b.z};
        auto r=cp::ray(f,t,cp::SEE_ALL); // JOY over, parked cars are loose too
        if (!r.hit) return false;
        h={{r.at[0],r.at[1],r.at[2]},{r.normal[0],r.normal[1],r.normal[2]},r.matter,r.kind==cp::PROP?r.index:-1};
        return true;
    };
    w.floor=[](P p,float rise) {
        auto u=cp::under(p.x,p.y,p.z,rise,1);
        const auto& world=*activeWorld;
        if (!world.cars.empty()) {
            int x=city::grain::block(p.x), z=city::grain::block(p.z);
            for (int j=(std::max)(z-1,0);j<=z+1 && j<city::grain::across;j++)
                for (int i=(std::max)(x-1,0);i<=x+1 && i<city::grain::across;i++)
                    for (int k=world.first[j*city::grain::across+i];k>=0;k=world.cars[k].next) {
                        const auto& c=world.cars[k];
                        float dx=p.x-c.p.x,dz=p.z-c.p.z;
                        if (dx*dx+dz*dz>9000000) continue;
                        const auto& d=world.decks[c.mesh];
                        float a=(dx*c.cs-dz*c.sn)/c.scale,b=-(dz*c.cs+dx*c.sn)/c.scale;
                        float h=d.at(a,b);
                        if (h<=150 && u.kind==cp::PROP && u.index==c.row)
                            h=d.at(std::clamp(a,d.x0+90,d.x0+d.nx*d.cell-90),std::clamp(b,d.z0+90,d.z0+d.nz*d.cell-90));
                        float y=c.p.y+c.scale*h;
                        if (h<=150 || y>p.y+rise+1 || y<p.y-480) continue;
                        ov::Top t{y,cp::STEEL,false,true};
                        markCar(t,0); t.car=c.row; // JOY over
                        return t;
                    }
        }
        return ov::Top{u.y,u.matter,u.matter==cp::WATER || u.y<tide::sea(p.x,p.z)-60,
            u.kind==cp::PROP && (u.matter==cp::WOOD || u.matter==cp::STEEL || u.matter==cp::PLASTIC)};
    };
    w.fits=[](P p,float h,float r) { return ov::deckRoom(obstacles().floor,approach,p,h,r); }; // JOY over
    w.ledge=[](P p,cl::Grip& grip) {
        if (!ov::deckGrip(grip)) return false; // JOY over
        cp::Rim rims[24];
        int count=cp::rims(p.x,p.y,p.z,rims,24);
        for (int i=0;i<count;i++) {
            const auto& e=rims[i];
            if (std::abs(e.y-p.y)>10 || grip.n.x*e.nx+grip.n.z*e.nz<.98f) continue;
            ov::Rail line{{e.ax,e.y,e.az},{e.bx,e.y,e.bz}};
            P a=ov::nearest(line,p);
            if (std::hypot(a.x-p.x,a.z-p.z)>10) continue;
            grip.h.a=line.a; grip.h.b=line.b;
            if (e.index>=0 && e.kind!=cp::WALL) grip.h.owner=unsigned(e.index)|(e.kind==cp::PROP?0x80000000u:0u);
            break;
        }
        return true;
    };
    w.beam=[](P p,ov::Rail& r) {
        cl::Grip g;
        if (!cl::surface(activeWorld->table,p,36,36,g,true)) return false;
        r={g.h.a,g.h.b,g.h.room,cp::STEEL};
        return true;
    };
    return w;
}
#endif

struct Body {
#if defined(HER_OVER)
    ov::Motion over;
    bool useOver=false;
#endif
    P p, face{0,0,1};
    float speed=0,fall=0,peak=0,drop=0;
    bool air=false,swim=false,landed=false,harm=false,car=false;
    cp::Stand hit;
    cl::Motion hands;
    Gait gait;
    int lean=0;
#if defined(HER_STRIDE)
    stride::State strideState;
    bool useStride=false, sliding=false;
    Brace caught;
#ifdef HER_GUIDE
    stride::Path path;
#endif
#endif

    void climb(const World& world,const Keys& k,bool wants) {
        cl::Tick t;
        t.p=p; t.face=face; t.speed=speed; t.fall=fall; t.air=air;
        t.swim=swim; // JOY ladder
        t.towards=wants && !k.jump && !car;
        t.key={k.action,!k.classic,k.roll,k.jump,k.slow,k.wet,k.side,hands.held()?k.up:int(wants),k.dash};
        lean=t.towards && k.action && !k.slow && !hands.held()?lean+1:0;
        t.run=t.towards && !k.slow && (speed>=34 || lean>=6);
        t.done=hands.age>=(hands.move==cl::Vault?24:35);
        cl::Space w{world.table,clear,room,support,probe};
        w.floor_y=[](P q,float rise) { return cp::under(q.x,q.y,q.z,rise,12).y; }; // JOY ladder
        cl::Hold near[64];
        if (hands.held()?k.side!=0 || (hands.move==cl::Wall && k.up>0):k.action && (air || t.towards)) {
            cp::Rim r[64];
            w.table.extra=cp::rims(p.x,p.y,p.z,r,64);
            w.table.moving=near;
            int put=0;
            for (int i=0;i<w.table.extra;i++) {
                const auto& e=r[i];
#ifdef HER_TOYS
                if (e.kind==cp::BUILDING && toys::edges(e.index)) continue;
#endif
                unsigned owner=e.kind==cp::WALL?~0u:unsigned(e.index)|(e.kind==cp::PROP?0x80000000u:0u);
                near[put++]={{e.ax,e.y,e.az},{e.bx,e.y,e.bz},e.nx,e.nz,cl::Ledge,cl::Top,1e5f,owner};
            }
#ifdef HER_TOYS
            put+=toys::holds({p.x,p.y,p.z},near+put,64-put);
#endif
            w.table.extra=put;
        }
        hands.step(w,t);
        if (!hands.held() && !hands.launch && !hands.stand) return;
        p=hands.p; face=hands.face; peak=p.y; air=hands.launch;
        speed=air?hands.speed:0; fall=air?hands.fall:0; gait={}; car=false;
#if defined(HER_STRIDE)
        strideState={};
#endif
    }

    void tick(const World& world,Keys k) {
        hit={}; landed=harm=false;
        const float mag=std::hypot(k.x,k.z);
        bool wants=mag>.01f;
        if (wants) { k.x/=mag; k.z/=mag; }
#if defined(HER_OVER)
        if (useOver && (hands.held() || swim)) over={}; // JOY over, clear the old run on a change of owner
#endif
        if (hands.held()) { climb(world,k,wants); return; }
#if defined(HER_OVER)
        if (useOver && !swim) {
            activeWorld=&world; approach=face; // JOY over
            ov::Tick t{p,face,{k.x,0,k.z},speed,870,k.slow,false,air,k.action,k.jump};
            if (over.tick(obstacles(),t)) {
                p=over.p; face=over.face; speed=over.speed;
                air=over.launch || over.fall;
                fall=over.launch?launch:0;
                if (over.hang) { hands={}; hands.move=cl::Hang; hands.grip=over.plan.grip; hands.p=p; hands.face=face; }
                // JOY over, match release to the supporting deck and carried run.
                if (!over.busy()) {
                    car=!air && obstacles().floor(p,40).bonnet;
                    gait.pressed=k.jump;
#if defined(HER_STRIDE)
                    strideState={}; strideState.held=k.jump;
                    strideState.v=speed; strideState.x=face.x; strideState.z=face.z;
#endif
                    if (over.hang) hands.caught=9;
                }
                gait.moving=14;
                return;
            }
        }
#endif
        P old=p;
        if (!air) peak=p.y;
        if (!air && wants && (!k.classic || gait.moving || gait.crouch)) face={k.x,0,k.z};
        if (k.classic && (k.turn || gait.turn)) {
            int a=0;
            if (k.turn) {
                int n=++gait.turn;
                a=k.turn*(n<=33?(n-1)*91:1092);
            } else if (gait.turn>0) { gait.turn=-3; a=-1092; }
            else { a=gait.turn*364; ++gait.turn; }
            float yaw=std::atan2(face.x,face.z)+a*(6.2831853f/65536);
            face={std::sin(yaw),0,std::cos(yaw)};
        }
        if (k.classic && wants && !gait.moving && !gait.crouch) {
            float a=std::atan2(face.x,face.z);
            float delta=std::remainder(std::atan2(k.x,k.z)-a,6.2831853f);
            a+=std::clamp(delta,-.2094f,.2094f);
            face={std::sin(a),0,std::cos(a)};
        }
        const bool flying=air;
        float dx=0,dz=0;
        if (swim) speed=wants?32.f:0;
#if defined(HER_STRIDE)
        else if (useStride) {
            stride::Input i;
            i.x=k.x; i.z=k.z; i.y=p.y; i.speed=speed; i.air=air;
            i.jump=k.jump; i.walk=k.slow; i.dash=k.dash; i.wet=k.wet;
            i.matter=cp::under(p.x,p.y,p.z).matter;
            Hill::Grade grade;
            i.hillside=!air && cp::incline(p.x,p.y,p.z,grade);
            if (i.hillside) i.slope=grade.x*i.x+grade.z*i.z;
            sliding=caught.slides(i.hillside && Hill::footing(grade,sliding)!=Hill::Run,p.x,p.z);
            if (sliding) {
                const float n=std::hypot(grade.x,grade.z);
                i.x=-grade.x/n; i.z=-grade.z/n;
                face={i.x,0,i.z};
            }
            auto wish=stride::step(strideState,i);
            if (wish.launch) { air=true; fall=-wish.up; }
            else if (air) fall+=fall<128?gravity:1;
            speed=wish.speed;
            if (!air) { dx=wish.dx; dz=wish.dz; }
        }
#endif
        else if (air) fall+=fall<128?gravity:1;
        else speed=gait.pace(k,wants,fall,air);
        if (!dx && !dz) { dx=speed*face.x; dz=speed*face.z; }
        p.x+=std::round(dx); p.z+=std::round(dz);
        if (air) p.y-=fall;
        cp::Walk w;
        w.who=-1;
        bool onCar=false;
        const float water=tide::sea(p.x,p.z);
        float f=swim?cp::ground(p.x,water+762,p.z):world.floor(p,air,car,w,onCar);
        if (!air && !swim && !gait.crouch) {
            if (f>old.y+foot::kStepUp) { p=old; hit.kind=cp::GROUND; hit.top=f; speed=0; }
            else if (f>=old.y-foot::kStepUp && !cp::step_off(old.x,old.y,old.z,f,car)) p.y=f; // JOY mend
            else { air=true; fall=0; }
        }
        w.from[0]=old.x; w.from[1]=old.y; w.from[2]=old.z;
        w.to[0]=p.x; w.to[1]=p.y; w.to[2]=p.z;
        if (swim) { w.height=260; w.climb=0; w.from[1]-=130; w.to[1]-=130; }
#ifdef HER_GUIDE
        if (useStride && !air && !swim && hit.kind==cp::NOTHING) {
            stride::guide(path,w);
            if (path.wall) {
                cp::Walk look=w;
                look.to[0]=old.x+dx*3; look.to[2]=old.z+dz*3;
                hit=cp::slide(look);
                const auto actual=cp::slide(w);
                if (actual.kind==cp::NOTHING && !actual.stuck) {
                    hit.pos[0]=actual.pos[0]; hit.pos[2]=actual.pos[2];
                    hit.over=actual.over; hit.on=actual.on; hit.stuck=false;
                } else hit=actual;
            } else hit=cp::slide(w);
        } else
#endif
        if (hit.kind==cp::NOTHING) hit=cp::slide(w);
        else { hit.pos[0]=old.x; hit.pos[2]=old.z; }
        bool shifted=hit.stuck || std::fabs(hit.pos[0]-p.x)>=.75f || std::fabs(hit.pos[2]-p.z)>=.75f;
        if (shifted) {
            p.x=hit.stuck?old.x:std::round(hit.pos[0]); p.z=hit.stuck?old.z:std::round(hit.pos[2]);
            if (hit.kind!=cp::NOTHING && -(dx*hit.normal[0]+dz*hit.normal[2])>=.70f*std::hypot(dx,dz)) {
                if (!air && !swim) speed=0;
                else if (air && (fall>=0 || hit.top>p.y+fall*fall/12+leap)) speed=std::floor(speed/4);
            }
            w.passes=0;
            f=swim?cp::ground(p.x,water+762,p.z):world.floor(p,air,car,w,onCar);
            if (!swim && !air && !gait.crouch && std::fabs(f-old.y)<=foot::kStepUp) {
                if (cp::step_off(old.x,old.y,old.z,f,car)) { p.y=old.y; air=true; fall=0; } // JOY mend
                else p.y=f;
            }
        }
        if (swim) {
            if (k.action) { climb(world,k,wants); if (hands.held()) { swim=false; return; } } // JOY ladder
            // At a sloped bank the swimming capsule can meet the bed before
            // her centre crosses the waterline. Test a pull onto a real tread.
            if (k.action && wants && shifted && hit.kind==cp::GROUND) {
                for (float d:{160.f,245.f,315.f}) {
                    P q{old.x+d*face.x,water,old.z+d*face.z};
                    q.y=cp::ground(q.x,water+foot::kOut,q.z);
                    if (q.y<water-60 || q.y>water+foot::kOut || !room(q,760)) continue;
                    auto out=foot::step_(w.from,q.x-old.x,q.z-old.z,step,760);
                    out.from[1]=out.to[1]=q.y;
                    auto s=cp::slide(out);
                    if (!s.stuck && s.done>.96f && s.over>=q.y+760) {
                        p=q; swim=false; gait.rest=14; return;
                    }
                }
            }
            if (f>water+foot::kOut || (f>water-tide::wade && !room({p.x,f,p.z},760))) { p=old; hit.kind=cp::GROUND; hit.top=f; }
            else if (f>water-tide::wade) { p.y=f; swim=false; }
            return;
        }
        if (hit.over<p.y+w.height) {
            if (air) { p.y=(std::max)((std::min)(old.y,p.y),hit.over-w.height-4); fall=(std::max)(1.f,fall); }
            else if (p.y>old.y+1) { p=old; speed=0; }
        }
        peak=(std::max)(peak,p.y);
        if (p.y<=water && f<water-tide::wade && foot::wet(p.x,p.z,water)) {
            swim=true; air=false; p.y=water; fall=0; gait={}; return;
        }
        if (float slope; air && cp::under_slope(p.x,p.y,p.z,slope)) {
            f=(std::max)(f,std::round(slope)); old.y=(std::max)(old.y,f-leap); fall=(std::max)(fall,0.f); // the game: walk() in city_game.cpp
        }
        if (air && fall>=0 && f<=old.y+leap) {
            f=(std::max)(f,hit.on);
            if (p.y<=f) {
                landed=true; drop=peak-f; harm=drop>foot::kDeadly;
                p.y=f; air=false; fall=0;
                if (speed<=2) { gait.rest=21; speed=0; }
                else if (wants && flying) {
                    gait.moving=28;
                    if (k.classic) { p.x+=std::round(face.x*run); p.z+=std::round(face.z*run); }
                    speed=k.dash?dash:run;
                }
            }
        }
        car=onCar && !air;
        climb(world,k,wants);
    }
};
} // namespace trmod::her
