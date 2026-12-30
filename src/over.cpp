#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "over.h"
#include "common.h"
#include "game_tr1.h"
#include "action_key.h"
#include "city_tops.h"
#include "city_life.h"
#include "city_sound.h"
#include "feelsound.h" // JOY sound
#include "city_crowd_play.h"
#include "city_wild_detail.h"
#include "country_floor.h"
#include "lara_moves.h"

namespace trmod { namespace loose { void resting(float,float,void (*)(float,float,float,float,float,int)); } }
namespace trmod { namespace city { namespace over {
namespace {
constexpr float x0=kX*1024.f,z0=kZ*1024.f,y0=2560,turn=65536/6.283185307f;
template<class T> T& field(uint8_t* p,uint32_t off) { return *reinterpret_cast<T*>(p+off); }
int16_t& small(uint8_t* p,uint32_t off) { return field<int16_t>(p,off); }
int16_t& info(uint32_t off) { return small(tr1::lara_info(),off); }
Point position(uint8_t* it) {
    return {field<int>(it,tr1::ITEM_POS_X)-x0,y0-field<int>(it,tr1::ITEM_POS_Y),field<int>(it,tr1::ITEM_POS_Z)-z0};
}
void put(float* out,Point p) { out[0]=x0+p.x; out[1]=y0-p.y; out[2]=z0+p.z; }
Point dir(float a) { return {std::sin(a),0,std::cos(a)}; }
bool flying(uint8_t* it) { return (field<uint16_t>(it,tr1::ITEM_FLAGS)&tr1::ITEM_AIRBORNE)!=0; }
struct Control {
    uint8_t* item=nullptr;
    Tick t;
    Motion m;
    bool own=false,town=false,wasAir=false;
    int brace=0,mask=0,rolling=0;
    float high=0;
    const CarPose* cars=nullptr;
    int count=0;
    Furniture loose;
    climb::Table table;
} c;

// The floor and ceiling hooks at Home include the country height field.
// GetHeight writes two scratch locations used later for sectors and triggers.
struct Sector { Top base; float ceiling=-1e6f; };
Sector sector(Point p) {
    int16_t room=small(c.item,tr1::ITEM_ROOM);
    const int x=std::lround(x0+p.x),y=std::lround(y0-p.y),z=std::lround(z0+p.z);
    auto* f=reinterpret_cast<tr1::GetFloorFnT>(g_base+tr1::RVA_GET_FLOOR)(x,y,z,&room);
    if (!f || room<0 || room>=tr1::HOME_ROOMS) return {};
    auto& type=field<int>(g_base,tr1::RVA_HEIGHT_TYPE);
    auto& trigger=field<void*>(g_base,tr1::RVA_TRIGGER_INDEX);
    const int save=type;
    void* old=trigger;
    const int ground=reinterpret_cast<tr1::GetHeightFnT>(g_base+tr1::RVA_GET_HEIGHT)(f,x,y,z);
    const int ceiling=reinterpret_cast<tr1::GetHeightFnT>(g_base+tr1::RVA_GET_CEILING)(f,x,y,z);
    type=save; trigger=old;
    if (ground==tr1::NO_HEIGHT || ceiling==tr1::NO_HEIGHT) return {};
    const bool wet=(small(tr1::rooms()+room*tr1::ROOM_SIZE,tr1::ROOM_FLAGS)&1)!=0;
    return {{y0-ground,cityphys::STONE,wet},y0-ceiling};
}
Top surfaceAt(Point p,float rise) {
    Top u;
    int box=-1;
    if (c.town) {
        const auto b=cityphys::under(p.x,p.y,p.z,rise,1);
        if (b.kind==cityphys::PROP) box=b.index;
        u={b.y,b.matter,b.matter==cityphys::WATER,box>=0 &&
            (b.matter==cityphys::WOOD || b.matter==cityphys::STEEL || b.matter==cityphys::PLASTIC)};
    } else u=sector(p+up(10)).base;
    for (int i=0;i<c.count;++i) {
        const CarPose& car=c.cars[i];
        if (car.rail>=0 || car.slot>=0) continue;
        const CarTop s=car_top(car,p.x,p.z);
        // The first cell of a bonnet can be all air, the outline includes
        // the bumper. Use the inset rim already sampled for the walker.
        float y=s.top;
        if (!s.on) {
            if (box<0 || box!=car.thing || !s.rim) continue;
            y=s.rim;
        }
        if (y<=p.y+rise+1 && y>=p.y-480)
            return {y,cityphys::STEEL,false,true,true,car.thing};
    }
    return c.loose.top(p,rise,u);
}
bool roomAt(Point p,float h,float radius) {
    if (!c.town) {
        for (Point off : {Point{},Point{radius,0,0},Point{-radius,0,0},Point{0,0,radius},Point{0,0,-radius}}) {
            const auto u=sector(p+off);
            if (u.base.y>p.y+4 || u.ceiling<p.y+h) return false;
        }
        return true;
    }
    return deckRoom(surfaceAt,c.t.face,p,h,radius);
}
bool cast(Point a,Point b,Face& hit) {
    if (c.town) {
        bool got=ray(a,b,hit);
        if (got && hit.thing>=0 && a.y==b.y) for (int i=0;i<c.count;++i) {
            const CarPose& car=c.cars[i];
            if (car.thing!=hit.thing) continue;
            const Point way=unit(b-a);
            // Place the edge on the deck, a little inside the bumper.
            bool seen=false;
            for (float d=0;d<=96;d+=12) {
                const Point q=hit.at+way*d;
                const auto s=car_top(car,q.x,q.z);
                if (!s.on) continue;
                seen=true;
                if (s.top<a.y) continue;
                hit.at=q; seen=false; break;
            }
            if (seen) got=false;
            break;
        }
        return c.loose.cast(a,got ? hit.at : b,hit) || got;
    }
    const Point d=b-a;
    const int count=1+int((size(d)+std::fabs(d.y))/62);
    const auto solid=[](Point p) {
        auto s=sector(p);
        if (s.base.y>p.y || s.ceiling<p.y) return true;
        for (int i=0;i<c.count;++i) {
            const auto& car=c.cars[i];
            if (car.home<0 || p.y<car.p[1]) continue;
            const auto u=car_top(car,p.x,p.z);
            if (u.on && u.top>=p.y) return true;
        }
        return false;
    };
    for (int i=1;i<=count;++i) {
        Point q=a+d*(float(i)/count);
        if (!solid(q)) continue;
        Point from=a+d*(float(i-1)/count);
        for (int j=0;j<7;++j) {
            const Point mid=(q+from)*.5f;
            if (solid(mid)) q=mid; else from=mid;
        }
        Point n=std::fabs(d.y)>1 ? up(d.y>0 ? -1.f : 1.f) : Point{};
        if (!n.y) {
            n.x=float(solid(q-Point{4,0,0}))-float(solid(q+Point{4,0,0}));
            n.z=float(solid(q-Point{0,0,4}))-float(solid(q+Point{0,0,4}));
            n=unit(n);
        }
        hit={q,n,cityphys::STONE};
        return true;
    }
    return false;
}
bool risk(Point p) {
    if (c.town && wild::here() && wild::wet({p.x,p.y,p.z})) return true;
    if (!c.town) {
        const auto& f=country::field();
        const int i=int(((p.x+x0)/1024-f.x0)*f.sub+.5f),j=int(((p.z+z0)/1024-f.z0)*f.sub+.5f);
        if (i>=0 && j>=0 && i<f.nx && j<f.nz && f.kind[size_t(i)*f.nz+j]==country::Water) return true;
    }
    for (int i=0;i<c.count;++i) {
        const auto& car=c.cars[i];
        if (car.slot>=0 && std::fabs(car.p[1]-p.y)<900 &&
            std::hypot(p.x-car.p[0],p.z-car.p[2])<1450) return true;
    }
    return false;
}
bool beam(Point p,Rail& r) {
    climb::Grip g;
    if (!c.town || !climb::surface(c.table,p,38,50,g,true)) return false;
    r={g.h.a,g.h.b,g.h.room,cityphys::STEEL};
    return size(nearest(r,p)-p)<r.width*.5f+45;
}
bool ledge(Point lip,climb::Grip& grip) {
    if (!c.town) return true;
    if (wild::gone({lip.x,lip.y,lip.z}) || !deckGrip(grip)) return false;
    cityphys::Rim rims[24];
    const int n=cityphys::rims(lip.x,c.t.p.y,lip.z,rims,24);
    for (int i=0;i<n;++i) {
        const auto& e=rims[i];
        if (std::fabs(e.y-lip.y)>10 || dot(grip.n,{e.nx,0,e.nz})<.98f) continue;
        Rail r{{e.ax,e.y,e.az},{e.bx,e.y,e.bz}};
        if (size(nearest(r,lip)-lip)>10) continue;
        grip.h.a=r.a; grip.h.b=r.b;
        if (e.index>=0 && e.kind!=cityphys::WALL) grip.h.owner=unsigned(e.index)|(e.kind==cityphys::PROP ? 0x80000000u : 0u);
        break;
    }
    return true;
}
const World world{cast,surfaceAt,roomAt,risk,beam,ledge};

void pose(uint8_t* it,int anim,int offset=0) {
    auto* rec=field<uint8_t*>(g_base,tr1::RVA_ANIMS_PTR)+tr1::ANIM_STRIDE*anim;
    small(it,tr1::ITEM_ANIM)=int16_t(anim);
    small(it,tr1::ITEM_FRAME)=int16_t((std::min)(small(rec,tr1::ANIM_FIRST_FRAME)+offset,int(small(rec,tr1::ANIM_FRAME_END))));
    small(it,tr1::ITEM_STATE)=small(it,tr1::ITEM_GOAL)=small(rec,tr1::ANIM_STATE);
}
void place(uint8_t* it,const Motion& m) {
    field<int>(it,tr1::ITEM_POS_X)=std::lround(m.p.x+x0);
    field<int>(it,tr1::ITEM_POS_Y)=std::lround(y0-m.p.y);
    field<int>(it,tr1::ITEM_POS_Z)=std::lround(m.p.z+z0);
    small(it,tr1::ITEM_ROT_Y)=small(g_base,tr1::RVA_MOVE_ANGLE)=int16_t(std::lround(std::atan2(m.face.x,m.face.z)*turn));
}
void draw(const Motion& m) {
    const Plan& a=m.plan;
    const float f=m.phase;
    const Point side=right(m.face);
    moves::Want v;
    v.phase=f;
    v.yaw=std::atan2(m.face.x,m.face.z);
    const float tuck=4*f*(1-f);
    float hip=390;
    const auto mark=[&](int i,Point q) {
        put(i<2 ? v.hand[i] : v.foot[i-2],q);
        v.held|=uint8_t(1<<i);
    };
    const float x=dot(m.p-a.lip,a.way);
    Point pelvis=m.p;
    switch (a.move) {
    case Balance:
        v.move=m.wobble ? moves::BalanceWobble : m.speed>25 ? moves::BalanceRun : moves::BalanceWalk;
        if (m.wobble) v.phase=1-m.wobble/17.f;
        for (int i=0;i<2;++i) {
            const float sign=i ? 1.f : -1.f;
            put(v.hand[i],m.p+side*(sign*346)+up(566));
            v.guided|=uint8_t(1<<i);
            const float step=std::remainder(f-i*.5f,1.f);
            if (std::fabs(step)<.18f || !m.speed)
                mark(i+2,nearest(m.rail,m.p+m.face*(m.speed ? -step*(m.speed>25 ? 694.f : 521.f) : sign*54))+up(10));
        }
        break;
    case Two:
        v.move=moves::WallTwo;
        v.dir[1]=1;
        for (int i=0;i<2;++i) {
            const float sign=i ? 1.f : -1.f;
            if (f>=.72f) mark(i,a.grip.at+side*(sign*94)+up(9));
            if (f>=.17f+i*.27f && f<.4f+i*.27f)
                mark(i+2,a.lip+side*(sign*65)+a.grip.n*22-up(a.height-(.54f+.52f*i)*(a.height/3.1f)));
        }
        hip+=ease(f)*(a.lip.y-m.p.y-700);
        break;
    case Duck:
        v.move=moves::BentRun;
        v.phase=std::fmod(m.age/16.f,1.f);
        hip-=bound((762-a.head)*.67f,60,225)*ease(f*5)*ease((1-f)*5);
        v.pitch=-.95f*ease(f*5)*ease((1-f)*5);
        break;
    case Pull:
        v.move=moves::QuickPull;
        hip-=210*tuck;
        if (f>.13f && f<.65f) for (int i=0;i<2;++i)
            mark(i,a.lip+a.way*a.post+right(a.way)*a.lane+side*(i ? 92.f : -92.f)+up(10));
        if (f>.55f && f<.81f) mark(3,a.lip+a.way*(a.post+72)+right(a.way)*a.lane+side*55+up(14));
        break;
    case Step:
        v.move=moves::StepOn;
        hip-=124*tuck;
        if (!a.down && !a.seat && x>-135 && x<186)
            mark(3,a.lip+a.way*(std::min)(80.f,a.depth*.5f)+side*(a.lane+45)+up(14));
        break;
    case Hip: case Hurdle:
        v.move=a.move==Hip ? moves::HipSlide : a.hand<0 ? moves::HurdleLow :
            a.hand ? moves::HurdleRight : moves::HurdleLeft;
        // The knees take the sharp rise of the boot path. The pelvis
        // takes a single arc with a flatter middle when sliding.
        pelvis.y=a.from.y+(a.end.y-a.from.y)*ease(f);
        if (a.move==Hip) {
            const float y=a.lip.y+77;
            pelvis.y+=(y-390-pelvis.y)*ease(f/.32f)*ease((1-f)/.32f);
        } else pelvis.y+=(a.height*.60f+28)*tuck;
        if (a.hand>=0 && x-a.post>-175 && x-a.post<146)
            mark(a.hand,a.lip+a.way*a.post+side*(a.hand ? 96.f : -96.f)+up(11));
        for (int i=0;i<2;++i) {
            const Point foot=m.p+side*(i ? 64.f : -64.f)+m.face*(a.move==Hip ? 194.f : 50.f);
            const float d=dot(foot-a.lip,a.way);
            if (d>-45 && d<a.depth+45) mark(i+2,{foot.x,a.lip.y+27+32*tuck,foot.z});
        }
        break;
    case Link: v.move=moves::HurdleLow; break;
    default: return;
    }
    if (a.tread && x>-50 && x<a.post*.65f)
        mark(2,a.from+a.way*(a.nearEdge+a.post*.34f)-side*46+up(a.tread+12));
    if (a.seat) {
        if (a.hand>=0 && x>-175 && x<132) mark(a.hand,a.lip+side*(a.hand ? 96.f : -96.f)+up(11));
        const float s=(a.depth+a.back)*.5f;
        if (x>s-67 && x<s+70) mark(3,a.from+a.way*(a.nearEdge+s)+side*46+up(a.seat+12));
    }
    put(v.body,pelvis+up(hip));
    feelsound::vault(m,v.held); // JOY sound
    moves::want(v);
}
void sound(Point p,int matter,float weight) {
    const float at[]={p.x,p.y,p.z};
    citysound::hit(at,uint8_t(matter),weight,11,false);
}
void hear(const Motion& m) {
    if (feelsound::active()) return; // JOY sound
    const Plan& a=m.plan;
    const float at[]={m.p.x,m.p.y+485,m.p.z};
    if (a.move==Balance) {
        const float step=m.speed>25 ? .05f : 1.f/30;
        if (m.speed>0 && std::fmod(m.phase,.5f)<step) sound(m.p,a.matter,9);
        return;
    }
    if (m.age==1) {
        citysound::play("brush_wool",at,.24f);
        if (a.move==Pull || a.move==Two) citysound::play("kc_breath",at,.26f,1.12f);
    }
    if (a.move==Two && (m.age==5 || m.age==10 || m.age==16)) sound(m.p,a.matter,18);
    if (m.age==int(.36f*a.ticks) && (a.move==Step || a.move==Pull || a.hand>=0)) sound(a.lip,a.matter,12);
    if (a.move==Hip && m.age==8) citysound::play("brush_nylon",at,.32f);
}
void freeHands(uint8_t* it) {
    Tick t=c.t;
    t.p=position(it);
    t.air=flying(it);
    if (t.air || info(tr1::INFO_GUN_STATUS) || small(it,tr1::ITEM_STATE)>tr1::ST_STOP) { c.mask=0; return; }
    const auto& crowd=crowd_pose();
    if (crowd.on && (crowd.shape.slip>.02f || crowd.shape.hand[0].w || crowd.shape.hand[1].w)) {
        c.mask=0;
        return; // The existing shoulder turn and hands on people own this picture.
    }
    if (t.speed>=28 && size(t.p-c.t.p)<t.speed*.58f) c.brace=7;
    else if (c.brace) --c.brace;
    const bool walk=t.slow || small(it,tr1::ITEM_STATE)==tr1::ST_WALK;
    Hands h;
    if (c.brace || walk) h=hands(world,t,c.brace>0);
    if (h.mask) {
        moves::Want v;
        v.move=moves::Touch;
        v.yaw=std::atan2(t.face.x,t.face.z);
        put(v.body,t.p+up(390));
        v.held=uint8_t(h.mask);
        for (int i=0;i<2;++i) if (h.mask&(1<<i)) put(v.hand[i],h.mark[i]);
        moves::want(v);
        if (!c.mask && !feelsound::palm(h.matter,c.brace?1.f:.22f)) sound(h.mark[h.mask&1 ? 0 : 1],h.matter,c.brace ? 18.f : 3.f); // JOY sound
    }
    c.mask=h.mask;
}
Tick input(uint8_t* it) {
    Tick t;
    t.p=position(it); t.face=dir(small(it,tr1::ITEM_ROT_Y)/turn);
    t.speed=float(small(it,tr1::ITEM_SPEED)); t.air=flying(it);
    const auto* iface=field<uint8_t*>(g_base,tr1::RVA_IFACE_PTR);
    const bool modern=iface && (iface[tr1::IFACE_FLAGS]&2) && *reinterpret_cast<const int*>(iface+tr1::IFACE_SCHEME)!=3;
    const bool pad=iface && *reinterpret_cast<const int*>(iface+tr1::IFACE_PAD_SCHEME)==6;
    const unsigned in=raw_input_flags();
    t.action=(in&(modern || pad ? tr1::IN_ACTION_MODERN : tr1::IN_ACTION_CLASSIC)) && actkey::holder().who==actkey::Nobody;
    t.jump=(in&tr1::IN_JUMP)!=0;
    t.slow=(in&tr1::IN_SLOW)!=0;
    const float x=float(int((in&0x808)!=0)-int((in&0x404)!=0)),z=float(int(in&1)-int((in&2)!=0));
    if (modern) {
        const Point ref=dir(small(g_base,tr1::RVA_MOVE_REF_YAW)/turn);
        const float ax=raw_input_axis(0),az=raw_input_axis(1);
        t.wish=ax*ax+az*az>72*72 ? unit(ref*az+right(ref)*ax) : unit(ref*z+right(ref)*x);
    } else t.wish=unit(t.face*z+right(t.face)*(x*(z ? .4f : 1.f)));
    return t;
}
}

bool standing() { return c.item && c.town && !flying(c.item); }
bool owns(uint8_t* it) { return c.own && it==c.item; }
bool busy() { return c.own || c.m.busy(); }
void reset() { c={}; }

void before(uint8_t* it,bool allowed,bool town,bool climbing) {
    static const bool enabled=cfg_int(L"over",L"enabled",1)!=0;
    const auto& hook=hook::wall_link();
    if (!enabled || !it || !allowed || !ready() || !cityphys::ready() || (climbing && !c.m.busy()) || !climb::installed() ||
        field<int>(g_base,tr1::RVA_LEVEL_NUMBER)!=0 || !field<uint8_t*>(g_base,tr1::RVA_ANIMS_PTR) ||
        small(it,tr1::ITEM_HITPOINTS)<=0 || info(tr1::INFO_WATER_STATUS) ||
        info(tr1::INFO_GUN_STATUS) || (hook.attached && hook.attached())) {
        reset(); return;
    }
    if (it!=c.item || town!=c.town || size(position(it)-c.t.p)>700 ||
        std::fabs(position(it).y-c.t.p.y)>900) reset();
    c.item=it; c.town=town;
    c.cars=tops::nearby(c.count);
    c.t=input(it);
    c.loose.count=0;
    if (town) loose::resting(c.t.p.x,c.t.p.z,[](float x,float y,float z,float r,float h,int k) {
        c.loose.add(x,y,z,r,h,k);
    });
    if (town) {
        size_t n=0,b=0;
        const auto* rows=section("HOLD",n);
        if (rows!=c.table.rows) {
            const auto* cells=section("HCEL",b);
            c.table.bind(rows,n,cells,b);
        }
        wild::limits(c.table.low,c.table.high);
    }
    const int state=small(it,tr1::ITEM_STATE);
    if (c.t.air) {
        c.high=c.wasAir ? (std::max)(c.high,c.t.p.y) : c.t.p.y;
        c.wasAir=true; c.rolling=0;
    }
    if (!c.m.busy() && state!=tr1::ST_RUN && state!=tr1::ST_STOP && state!=tr1::ST_WALK) {
        c.m.seated=c.m.planted=false;
        c.m.approach=c.m.run=c.m.carry=0;
        c.m.jumping=c.t.jump;
        return;
    }
    c.own=c.m.tick(world,c.t);
    if (c.own) {
        if (c.m.age==1 && c.m.plan.hand>=0 && small(it,tr1::ITEM_ANIM)==0) {
            auto* run=field<uint8_t*>(g_base,tr1::RVA_ANIMS_PTR);
            const int foot=small(it,tr1::ITEM_FRAME)-small(run,tr1::ANIM_FIRST_FRAME);
            if (c.m.plan.move!=Hip) c.m.plan.hand=foot<11 ? 0 : 1;
        }
        c.rolling=c.mask=c.brace=0;
        pose(it,tr1::ANIM_STOP);
        small(it,tr1::ITEM_SPEED)=small(it,tr1::ITEM_FALL_SPEED)=0;
    }
}
void support(float x,float y,float z,bool air,float& best) {
    if (!c.item || !c.town || c.own || (air && small(c.item,tr1::ITEM_FALL_SPEED)<0)) return;
    Point q{x,y,z};
    if (size(q-c.t.p)>165) return;
    const Top looseTop=c.loose.top(q,air ? 120.f : 55.f,{});
    if (looseTop.y>best && looseTop.y>=y-130) best=looseTop.y;
    const Top u=floor(q,air ? 120.f : 55.f);
    if (u.y<=best || u.y<y-150 || u.water) return;
    Rail r;
    if (narrow(world,{x,u.y,z},r)) best=(std::max)(best,u.y);
}
bool after(uint8_t* it,climb::Motion* grip) {
    if (!c.item || it!=c.item) return false;
    Motion& m=c.m;
    if (!c.own) {
        if (c.wasAir && !flying(it)) {
            const float drop=c.high-position(it).y;
            if (drop>=3*metre && drop<=5*metre && size(c.t.wish)>.5f) c.rolling=20;
            c.wasAir=false;
        }
        if (c.rolling && !flying(it) && !c.t.jump && !info(tr1::INFO_GUN_STATUS)) {
            moves::Want v;
            if (c.rolling==20) feelsound::roll(); // JOY sound
            v.move=moves::Roll; v.phase=1-c.rolling/20.f;
            v.yaw=std::atan2(c.t.face.x,c.t.face.z);
            put(v.body,position(it)+up(390-185*4*v.phase*(1-v.phase)));
            moves::want(v);
            --c.rolling;
        } else { c.rolling=0; freeHands(it); }
        return false;
    }
    c.own=false;
    if (small(it,tr1::ITEM_HITPOINTS)<=0 || info(tr1::INFO_WATER_STATUS) ||
        size(position(it)-c.t.p)>500 || std::fabs(position(it).y-c.t.p.y)>500) {
        reset(); return false;
    }
    place(it,m);
    field<uint16_t>(tr1::lara_info(),tr1::INFO_FLAGS_3C)&=0x7fff;
    auto& flags=field<uint16_t>(it,tr1::ITEM_FLAGS);
    flags&=uint16_t(~tr1::ITEM_AIRBORNE);
    small(it,tr1::ITEM_SPEED)=small(it,tr1::ITEM_FALL_SPEED)=0;
    if (m.busy()) {
        draw(m); hear(m);
    } else if (m.hang) {
        if (grip) {
            grip->move=climb::Hang; grip->grip=m.plan.grip;
            grip->p=m.p; grip->face=m.face;
            grip->age=grip->turning=grip->jump=grip->side=grip->up=0;
            grip->launch=grip->stand=grip->high=false;
            grip->angle=grip->tilt=0;
            grip->caught=9;
            if (m.queued) grip->jump=5;
            grip->targets();
        } else {
            pose(it,96,21);
            info(tr1::INFO_GUN_STATUS)=1;
        }
    } else {
        const bool air=m.launch || m.fall;
        if (air) {
            pose(it,tr1::ANIM_FALL_FORWARD);
            flags|=tr1::ITEM_AIRBORNE;
            small(it,tr1::ITEM_FALL_SPEED)=int16_t(m.launch ? -104 : 1);
        } else {
            pose(it,m.speed<2 ? tr1::ANIM_STOP : c.t.slow ? 1 : 0);
            if (!feelsound::foot(surfaceAt(m.p,30).matter,.82f)) sound(m.p,surfaceAt(m.p,30).matter,15); // JOY sound
        }
        small(it,tr1::ITEM_SPEED)=int16_t(std::lround(m.speed));
    }
    return true;
}
} } }
