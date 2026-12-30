// One muzzle, one first contact. Looking down the sights only chooses a point of convergence.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "city_gunplay.h"
#include "ropeway.h"
#include "nights.h" // JOY night
#include "lures.h" // JOY lure
#include "city_spread.h"
#include "city_marks.h"
#include "city_cars.h"
#include "city_data.h"
#include "city_life.h"
#include "city_loose.h"
#include "city_mind.h"
#include "city_people.h"
#include "city_physics.h"
#include "city_rooms.h"
#include "city_sound.h"
#include "city_walkers.h"
#include "city_watch.h"
#include "common.h"
#include "engine.h"
#include "vehicle_rt.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <mutex>

namespace trmod { namespace veh_rt { void street_damage(const GunHitResult&,int,const float*); } }
namespace trmod { namespace city {
// Before the renderer drops VERT and INDX, keep just the facing triangles of the reusable front modules.
struct FrontPoint { int16_t p[3]; uint16_t mat; };
static std::vector<FrontPoint> panels[255];
void gun_fronts(const File& f) {
    size_t n;
    const auto* m=f.get<Mesh>("MESH",n);
    const auto* ix=f.get<uint32_t>("INDX",n);
    const auto* v=f.get<Vertex>("VERT",n);
    for(unsigned i=0;i<f.first_prop && i<255;++i) {
        auto& out=panels[i]; out.clear();
        for(unsigned j=0;j<m[i].count[0];++j) {
            const auto& p=v[m[i].base+ix[m[i].first[0]+j]];
            out.push_back({{p.p[0],p.p[1],p.p[2]},p.mat});
        }
    }
}
} }
namespace trmod { namespace fight {
// The pose clock also holds the walker.
void freeze(uint32_t id,float ms);
bool still(uint32_t id);
namespace {
constexpr float M=434, X=city::kX*1024.f, Z=city::kZ*1024.f, farthest=100*M;
const minds::World* town=nullptr;
const minds::Now* her=nullptr;
template<class T> T& get(uint8_t* p,size_t off) { return *reinterpret_cast<T*>(p+off); }
uint32_t seed=0xa344bcf7;
float sample_roll(uint32_t& state) { state=1664525*state+1013904223; return float(state>>8)*(1.f/16777216); }
float roll() { return sample_roll(seed); }
float dot(const float* a,const float* b) { return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]; }
void point(float* to,const float* p,const float* d,float t) { for(int k=0;k<3;++k) to[k]=p[k]+d[k]*t; }
float towards(float* d,const float* from,const float* to) {
    for(int k=0;k<3;++k) d[k]=to[k]-from[k];
    const float t=std::sqrt(dot(d,d));
    if(t>.01f) for(int k=0;k<3;++k) d[k]/=t;
    return t;
}
bool adult(uint32_t id) { return town && town->book && id<uint32_t(town->book->citizens()) && town->book->age(id)>=18; }
bool upright(const walkers::Walker& w) {
    if(w.doing==walkers::Away || w.hid || w.doing==walkers::Lie || !adult(w.id)) return false;
    const Body* b=body(w.id);
    return !b || b->phase==Up || b->phase==Reels || b->phase==Wounded || b->phase==GivesUp;
}
Loud reports[32];
unsigned total=0;
std::atomic<float> angle{0};
float heat=0, pace=0, target[3];
Gun current=NoGun;
bool locked=false, sights=false, offhand=false;
int marker=0;
double aimedAt=-10, lastAlarm=-10;
uint32_t warned=minds::kNobody;
int pellets=0;
struct Contact {
    rope::RiderHit rider;
    cityphys::Ray surface;
    Hit person{};
    veh_rt::GunHitResult owned;
    float t=farthest;
    int article=-1, car=-1;
    bool human=false, lara=false;
};
Contact trace(const float* from,const float* d,uint32_t who) {
    Contact c;
    float to[3];
    point(to,from,d,c.t);
    c.surface=cityphys::ray(from,to);
    if(c.surface.hit) c.t*=c.surface.t;
    if(ray(from,d,c.t,who,c.person) && c.person.t<c.t && adult(c.person.citizen)) {
        c.t=c.person.t; c.human=true;
    }
    if(who!=minds::kLara && her) {
        const float q[]={her->x-from[0],her->y+465-from[1],her->z-from[2]};
        const float t=dot(q,d);
        const float x=q[0]-d[0]*t,z=q[2]-d[2]*t;
        const float y=std::max(0.f,std::abs(q[1]-d[1]*t)-205);
        const float disc=110*110-x*x-y*y-z*z;
        if(t>0 && disc>0 && t-std::sqrt(disc)<c.t) { c.lara=true; c.t=std::max(0.f,t-std::sqrt(disc)); }
    }
    c.article=loose::trace(from,d,c.t);
    c.car=city::traffic_ray(from,d,c.t);
    c.owned=veh_rt::registry_owner().ray_test(from[0]+X,2560-from[1],from[2]+Z,d[0],-d[1],d[2],c.t);
    if(c.owned.hit) c.t=c.owned.dist;
#ifdef WITH_RIDES
    c.rider=rope::target(from,d,c.t);
    if(c.rider.cabin>=0) {
        c.t=c.rider.distance;
        c.lara=c.human=false;
        c.owned.hit=c.surface.hit=false;
        c.car=c.article=-1;
    }
#endif
    return c;
}
#include "city_gunsound.inl"
#include "city_gunfx.inl"
#include "city_return_fire.inl"
}

float pistol_lift(uint32_t id) {
    for(const auto& g:guards) if(g.id==id) return g.lift;
    return 0;
}
int material(cityphys::Ray& r) { return r.kind==cityphys::BUILDING ? facing(r) : r.matter; }
minds::Move move(int slot,double minute) {
    for(const auto& g:guards) if(g.id!=minds::kNobody && minds::body(slot).id==g.id) {
        const auto& a=minds::body(slot).now;
        minds::Move m{};
        m.act=g.cover?city::ActKneel:city::ActPoint;
        m.look=minds::LookLara; m.at=minds::kLaraAt; m.seconds=.18f;
        if(g.cover && std::hypot(a.x-g.x,a.z-g.z)>180) {
            m.act=city::ActWalk; m.at=coverAt+int(&g-guards); m.pace=3; m.reach=.36f;
        }
        return m;
    }
    return minds::move(slot,minute);
}
bool where(int32_t at,float& x,float& z) {
    if(at<coverAt || at>=coverAt+2) return minds::where_is(at,x,z);
    const auto& g=guards[at-coverAt]; x=g.x; z=g.z;
    return g.cover;
}
void gun_sheet(bool loaded) { sheet=loaded; }
int fragments(Fleck* list,int room,float shot[4],float panes[][4],int* dark) {
    std::lock_guard<std::mutex> lock(fxGate);
    std::copy(shotAt,shotAt+4,shot);
    std::memcpy(panes,broken,sizeof broken);
    std::copy(outLamp,outLamp+lamps,dark);
    dark[lamps]=-1; lamps=0;
    int count=std::min(room,drawn);
    std::copy_n(sidearms,count,list);
    // Draw solid debris first, then the translucent jet.
    for(int pass=0;pass<3;++pass) for(const auto& a:chips)
        if(a.left>0 && (a.face.kind==Solid?0:a.face.kind==Ember?2:1)==pass && count<room) list[count++]=a.face;
#ifdef WITH_RIDES
    count+=nights::steam(list+count,room-count); // JOY night
    count+=lures::steam(list+count,room-count); // JOY lure
#endif
    return count;
}
void streets(const minds::World* world,const minds::Now* now) {
    town=world; her=now;
    if(!her) {
        current=NoGun; pellets=marker=0; total=0; heat=pace=0; angle=0;
        locked=false; aimedAt=lastAlarm=-10; warned=minds::kNobody;
        for(auto& g:guards) g={};
        clear_fx();
    }
}
bool in_town() {
    if(!her || eng::two() || !tr1::lara_item()) return false;
    return get<int16_t>(tr1::lara_item(),tr1::ITEM_ROOM)==253 && cityphys::ready();
}
float cone(Gun gun) { return opening(gun,pace,gun==current?heat:0); }
int spread(int size) { return int(angle.load(std::memory_order_relaxed)*size*.53f+.5f); }
void hold(uint32_t id,float ms) {
    if(ms>0 && adult(id)) freeze(id,ms);
}
int heard(Loud* out,int room,double since) {
    int n=0;
    for(unsigned i=std::min(total,32u);i && n<room;--i) {
        const Loud& s=reports[(total-i)%32];
        if(s.when>since && s.when<=minds::seconds()) out[n++]=s;
    }
    return n;
}

// The engine wants an ITEM only to find this point. Give AimWeapon its own angles and locks directly.
bool aim(float level[3]) {
    locked=false;
    if(!in_town()) return false;
    double o[3],v[3];
    sights=aim_mode_now() && aim_ray(o,v);
    uint32_t id=minds::kNobody;
    if(sights) {
        const float p[]={float(o[0])-X,2560-float(o[1]),float(o[2])-Z}, d[]={float(v[0]),-float(v[1]),float(v[2])};
        const auto c=trace(p,d,minds::kLara);
        point(target,p,d,c.t);
        if(!c.owned.hit && c.human && !c.lara && c.article<0 && c.car<0) id=c.person.citizen;
    } else {
        const float p[]={her->x,her->y+650,her->z};
        float best=.962f;
        for(int i=0;i<minds::bodies();++i) {
            const auto& w=minds::body(i);
            if(w.doing==walkers::Away || minds::indoors(i)!=(her->room>=0)) continue;
            const float x=w.now.x-p[0], z=w.now.z-p[2], l=x*her->lx+z*her->lz;
            if(l<200 || l>55*M || l*l<best*best*(x*x+z*z) || !upright(w)) continue;
            const float q[]={w.now.x,w.now.y+M*city::people_height(city::life_look(w.id))*(w.doing==walkers::Sit?.46f:.70f),w.now.z};
            float d[3];
            const float t=towards(d,p,q), a=l/t;
            if(a<=best || cityphys::ray(p,q).hit) continue;
            float reach=t;
            if(city::traffic_ray(p,d,reach)>=0) continue;
            best=a; id=w.id; std::copy(q,q+3,target);
        }
        if(id==minds::kNobody) return false;
    }
    if(id!=minds::kNobody && (warned!=id || her->seconds>aimedAt+2)) {
        provoke(id,AimedAt); warned=id; aimedAt=her->seconds;
    }
    level[0]=target[0]+X; level[1]=2560-target[1]; level[2]=target[2]+Z;
    return locked=true;
}

void fired(int weapon,const float muzzle[3],const float way[3],bool left) {
    if(weapon==Shotgun && pellets++%6) return;  // FireWeapon is called six times, with the game's spread already added
    const float p[]={muzzle[0]-X,2560-muzzle[1],muzzle[2]-Z};
    float d[]={way[0],-way[1],way[2]}, aimdir[3];
    if(locked && towards(aimdir,p,target)>1 && (sights || dot(aimdir,d)>.987f)) std::copy(aimdir,aimdir+3,d);
    offhand=left;
    shoot(minds::kLara,Gun(weapon),p,d,1);
}
void shoot(uint32_t who,Gun gun,const float p[3],const float way[3],float skill) {
    const bool hers=who==minds::kLara;
    if(gun< Pistols || gun>ServicePistol || (!hers && !adult(who)) || !(dot(way,way)>.001f)) return;
    const double now=minds::seconds();
    // FireWeapon can run just after FEEL polled this tick. Publish in the next clock interval.
    reports[total++%32]={p[0],p[1],p[2],std::nextafter(now,now+1),gun,who};
    if(now-lastAlarm>.55) { city::alarm(p[0]+X,p[2]+Z,45*1024); lastAlarm=now; }
    const float wide=hers?cone(gun):rounds[gun].run*std::max(1.f,skill);
    if(hers) {
        current=gun; heat=std::min(1.8f,heat+rounds[gun].kick); angle=cone(gun);
    }
    if(!hers) report(who,gun,p); // BANG
    muzzle_fx(p,way,gun,hers && offhand);
    unsigned noises=0;
    Hit hits[6]{};
    float power[6]={};
    int count=0;
    bool passed=false;
    const float inv=1/std::sqrt(dot(way,way));
    for(int k=0;k<(gun==Shotgun?6:1);++k) {
        float d[3];
        for(int j=0;j<3;++j) d[j]=way[j]*inv;
        const float u=roll();
        scatter(d,wide,u,roll());
        const Contact c=trace(p,d,who);
        const float force=damage(gun,c.t/M);
#ifdef WITH_RIDES
        if(c.rider.cabin>=0) {
            float at[3]; point(at,p,d,c.t);
            const bool killed=rope::injure(c.rider,force);
            citysound::play("impact_body",at,1.4f);
            if(hers) {
                marker=std::max(marker,killed?2:1);
                citysound::play(killed?"fg_kill":"fg_hit",p,1.3f);
            }
            continue;
        }
#endif
        if(c.owned.hit || c.car>=0 || c.article>=0 || (!c.lara && !c.human && c.surface.hit)) {
            impact(c,p,d,gun,noises);
        } else if(c.lara) {
            auto* it=tr1::lara_item();
            if(it && !god_mod.on) {
                auto& hp=get<int16_t>(it,tr1::ITEM_HITPOINTS);
                if(hp>0) hp=int16_t(std::max(0,int(hp)-int(force*3)));
            }
        } else if(c.human) {
            int i=0;
            while(i<count && hits[i].citizen!=c.person.citizen) ++i;
            if(i==count || c.person.part==Head) hits[i]=c.person;
            if(i==count) ++count;
            power[i]+=force;
        }
        if(!hers && !c.lara && !passed) passed=whizz(p,d,c.t,gun);
    }
    for(int i=0;i<count;++i) {
        auto& h=hits[i];
        Blow b{who,h.part,gun==Shotgun?Pellet:Bullet,power[i],{way[0],way[1],way[2]},{h.at[0],h.at[1],h.at[2]}};
        towards(b.dir,p,h.at);
        const Body* before=body(h.citizen);
        const bool alive=!before || before->phase!=Dead;
        if(!(hers && mindplay::outbreak_hit(h,b.dir)) && !strike(h.citizen,b)) continue;
        hold(h.citizen,40);
        citysound::play("impact_body",h.at,1.4f);
        if(!hers) continue;
        const Body* after=body(h.citizen);
        const int kind=alive && after && after->phase==Dead?2:1;
        if(kind>marker) {
            marker=kind;
            citysound::play(kind==2?"fg_kill":"fg_hit",p,1.3f);
        }
    }
}
void guns_step(float dt) {
    if(!her) return;
    if(marker) {
        extern void gun_marker(int);
        gun_marker(marker); marker=0;
    }
    pellets=0; locked=false;
    pace=std::min(1.f,std::hypot(her->vx,her->vz)/(4.5f*M));
    const bool ready=her->armed && in_town();
    if(ready && (get<uint16_t>(tr1::lara_item(),tr1::ITEM_FLAGS)&tr1::ITEM_AIRBORNE)) pace=1.5f;
    const int w=ready?get<int16_t>(tr1::lara_info(),tr1::INFO_GUN_TYPE):0;
    const Gun gun=w>0 && w<=Rifle?Gun(w):NoGun;
    if(gun!=current) { current=gun; heat=0; }
    heat*=std::exp(-dt*6.f);
    angle=cone(current);
    step_fx(dt);
    return_fire(dt);
}
} }
