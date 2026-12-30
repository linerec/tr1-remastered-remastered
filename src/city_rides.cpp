#ifndef WITH_RIDES
#define WITH_RIDES
#endif
#include "city_rides.h"
#include "city_moments.h"
#include "action_key.h"
#include "city_climb.h"
#include "city_data.h"
#include "city_people.h"
#include "city_physics.h"
#include <atomic>
#include <cmath>
#include <mutex>
#ifndef RIDES_VIEW
#include "common.h"
#include "game_tr1.h"
#include "year.h"
#include "weather.h"
#endif

namespace trmod { namespace rides {
namespace {
constexpr float pi=3.14159265f, tau=2*pi, M=434;
constexpr float kSaddle=0;                                   // the seat above the horse's own middle, metres
enum Part { Round, Tower, Frame, Rim, Boat, Pole, Crank, Mat, Bar, Rope, Gate, Horse, Count=Horse+24 };
struct P { float x=0,y=0,z=0; };
P operator+(P a,P b) { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
P operator-(P a,P b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
P operator*(P a,float w) { return {a.x*w,a.y*w,a.z*w}; }
float dist(P p) { return sqrtf(p.x*p.x+p.z*p.z); }
float unit(float x) { return (std::max)(0.f,(std::min)(1.f,x)); }
float ease(float x) { x=unit(x); return x*x*(3-2*x); }
P radial(float r,float y,float a) { return {r*sinf(a),y,r*cosf(a)}; }
P turn(P p,float a) { return {p.x*cosf(a)+p.z*sinf(a),p.y,p.z*cosf(a)-p.x*sinf(a)}; }
struct Base {
    P at;
    float angle=0,c=1,s=0,m=M;
    P world(P p) const { return at+P{p.x*c+p.z*s,p.y,p.x*s-p.z*c}*m; }
    P local(P p) const {
        p=(p-at)*(1/m);
        return {p.x*c+p.z*s,p.y,p.x*s-p.z*c};
    }
    float facing(float a) const { return pi-angle-a; }
};
struct Plan {
    Base base[3];
    city::Moving sails[32]={};
    int mills=0;
    city::Moving chairs[20]={};
    int nchairs=0;
    unsigned id[Count]={};
    const city::File* file=nullptr;
    bool load() {
        const auto* f=city::file();
        if (!f) { file=nullptr; return false; }
        if (file==f) return true;
        size_t n=0;
        const auto* keys=f->get<uint32_t>("RIDE",n);
        if (!keys || n!=Count) return false;
        for (int i=0;i<Count;++i) {
            id[i]=keys[i];
            if (id[i]>=f->first_chunk-f->first_prop) return false;
        }
        const auto* t=f->get<city::Thing>("THNG",n);
        int seen=0;
        size_t parts=0;
        const auto* sail=f->get<uint32_t>("SAIL",parts);
        mills=0;
        if (sail && parts==2 && sail[0]<f->first_chunk-f->first_prop)
            for (size_t j=0;j<n && mills<32;++j) if (t[j].mesh==f->first_prop+sail[1]) {
                auto& m=sails[mills++];
                const float a=t[j].yaw*(tau/65536);
                m.mesh=sail[0]; m.scale=t[j].scale/4096.f; m.tint=~0u;
                m.q[1]=-sinf(a*.5f); m.q[3]=cosf(a*.5f);
                m.p[0]=t[j].p[0]+m.scale*M*.122f*sinf(a); m.p[1]=t[j].p[1]+m.scale*M*1.321f;
                m.p[2]=t[j].p[2]-m.scale*M*.122f*cosf(a);
            }
        // Seasonal pier deckchairs (placed only in dry calm summer weather; replaces baked chairs in pier_furniture.py).
        nchairs=0;
        const int pier_id=city::prop("pier.0.0"), pier_id0=pier_id>=0 ? pier_id : city::prop("pier");
        const int chair_g=city::prop("pier_chair_g"), chair_w=city::prop("pier_chair_w");
        if (pier_id0>=0 && chair_g>=0 && chair_w>=0) {
            for (size_t j=0;j<n;++j) if (t[j].mesh==f->first_prop+unsigned(pier_id0)) {
                const float a=t[j].yaw*(tau/65536), sc=t[j].scale*(M/4096.f), c=cosf(a), s=sinf(a);
                const auto width=[](float x) {
                    if (x<=103.f) return 5.5f-.61f;
                    if (x<=108.f) return 5.5f+(x-103.f)/5.f*7.5f-.61f;
                    if (x<=128.f) return 13.f-.61f;
                    if (x<=133.f) return 13.f-(x-128.f)/5.f*7.5f-.61f;
                    if (x<=182.f) return 5.5f-.61f;
                    if (x<=188.f) return 5.5f+(x-182.f)/6.f*15.5f-.61f;
                    return 21.f-.61f;
                };
                static constexpr float xs[10]={31.f,57.f,82.f,140.f,160.f,176.f,199.f,202.f,205.f,219.f};
                for (int si=0;si<2 && nchairs<20;++si) {
                    const float side=si ? 1.f : -1.f;
                    for (int xi=0;xi<10 && nchairs<20;++xi) {
                        const float lx=xs[xi], lz=side*(width(lx)-1.43f);
                        auto& m=chairs[nchairs++];
                        m.mesh=unsigned(si ? chair_g : chair_w);
                        m.scale=t[j].scale/4096.f; m.tint=~0u;
                        m.p[0]=t[j].p[0]+(lx*c+lz*s)*sc;
                        m.p[1]=t[j].p[1];
                        m.p[2]=t[j].p[2]+(lx*s-lz*c)*sc;
                        const float qa=-(a+(si ? 0.f : pi))*.5f;
                        m.q[1]=sinf(qa); m.q[3]=cosf(qa);
                    }
                }
                break;
            }
        }
        for (size_t j=0;j<n && seen!=7;++j) for (int i=0;i<3;++i) {
            if (t[j].mesh!=f->first_prop+id[i]) continue;
            const auto& r=t[j];
            const float a=r.yaw*(tau/65536);
            base[i]={{r.p[0],r.p[1],r.p[2]},a,cosf(a),sinf(a),r.scale*(M/4096)};
            seen|=1<<i;
        }
        if (seen!=7) return false;
        file=f;
        return true;
    }
} plan, scenery;

enum Mode { Foot, Mounted, Cut, Top, Down, Dismount, OnRim, Enter, Sitting, Standing, Exit };
struct Clock {
    bool open=false;
    float round=0, speed=0, wheel=0, swing=0;
    int ticks=0, cycle=0, notch=0, part=0, wait=0, lap=-1;
    Mode mode=Foot;
    int seat=0, age=0;
    bool loading() const { return wait>0 && (lap==0 || lap==20 || lap<0); }
    int bottom() const { return (35-notch)%20; }
    bool onWheel() const { return mode>=Enter; }
    float rank(int i) const { return i/3*(pi/4)+round; }
    float crank(int i) const { return round*5+(i%3)*tau/3+(i/3%2)*pi; }
    P horse(int i) const { return radial(3.24f+1.42f*(i%3),1.596f+.222f*sinf(crank(i)),rank(i)); }
    float angle(int i) const { return i*(pi/10)+wheel; }
    P car(int i) const { return {17.5f*cosf(angle(i)),21+17.5f*sinf(angle(i)),0}; }
    float tilt(int i) const { return .024f*swing*sinf(ticks*.063f+i*1.75f); }
    P chair(int i) const { P a=car(i); return a+P{2.224f*sinf(tilt(i)), -2.224f*cosf(tilt(i)), -.274f}; }
    // Three get off and on at every stop; the others stay for another round.
    static bool stays(int i) { return i==4 || i==6 || i==9 || i==14 || i==16 || i==21; }
    bool taken(int i) const { return open && (i==1 || i==11 || i==19 || stays(i)); }
    void advance(bool run,bool queue) {
        open=run;
        if (run) {
            cycle=(cycle+1)%2550;
            speed=ease((cycle-750)/120.f)*ease((2550-cycle)/120.f);
            round=fmodf(round+speed*(tau*2/1680),tau);
        } else speed=0;
        if (run || onWheel()) {
            ++ticks;
            if (wait) {
                --wait;
                if (wait==0 && lap==20) lap=-1;
            } else if (++part>=225) {
                notch=(notch+1)%20;
                part=0;
                if (lap>=0) ++lap;
                if (lap==10) wait=90;
                else if (lap==20 || (lap<0 && queue)) wait=180;
            }
            wheel=(notch+part/225.f)*(pi/10);
            swing=unit(swing+(wait ? -.067f : .04f));
        } else swing=0;
    }
} now, picture, shown;
std::mutex lock;
std::atomic<float> music{-1}, organX{0}, organZ{0};
float radius(float y) { return 3.08f-.105f*y; }
P chute(float t) {
    const float y=11.8f-11.58f*unit(t);
    return radial(radius(y)+.628f,y,-5*pi*unit(t))+P{(std::max)(0.f,t-1)*50,0,0};
}
float slide(int age) {
    // Start gently, gain speed with the fall, brake on the straight.
    const float t=unit(age/244.f);
    return t*(.48f+.52f*t)+.066f*(1-powf(1-unit((age-244)/21.f),2));
}
float direction(float t) {
    const P v=chute(t+.001f)-chute(t);
    return atan2f(v.x,v.z);
}
// Shut in a downpour or a gale, and in the dark months while the children are at school.
bool open(float hour,int day) {
    if (hour<10 || hour>=23.5f || day<83 || day>=304) return false;
    return weather::rain()<.3f && weather::wind()<.75f;
}
void add(std::vector<city::Moving>& out,int base,int part,P p={},float yaw=0,float roll=0,unsigned paint=~0u) {
    const Base& b=scenery.base[base];
    const float a=-(b.angle+yaw)*.5f,s=sinf(a),c=cosf(a),u=sinf(roll*.5f),v=cosf(roll*.5f);
    const P q=b.world(p);
    out.push_back({{q.x,q.y,q.z},{s*u,s*v,c*u,c*v},scenery.id[part],paint,0,0,b.m/M});
}
bool visible[3]={};
unsigned colour(int r,int g,int b) { return unsigned(r+256*g+65536*b)|0xff000000u; }
}
bool draw(std::vector<city::Moving>& out,float hour,double seconds,float ex,float ez) {
    if (!scenery.load()) return false;
    { const std::lock_guard<std::mutex> keep(lock); shown=picture; }
    auto& w=shown;
    if (music.load()<0) {
        w.open=open(hour,year::today());
        w.round=w.open ? float(fmod(seconds*.24,tau)) : 0;
        w.wheel=w.open ? float(fmod(seconds*tau/150,tau)) : 0;
        w.ticks=int(fmod(seconds*30,100000));
    }
    for (int i=0;i<3;++i) visible[i]=dist(scenery.base[i].at-P{ex,0,ez})<(i==Frame?900:350)*1024.f;
    for (int i=0;i<scenery.mills;++i) {
        city::Moving m=scenery.sails[i];
        if (fabsf(ex-m.p[0])+fabsf(ez-m.p[2])>120*M) continue;
        const float a=float(fmod(seconds*1.1,tau))+i;
        m.q[0]=m.q[1]*sinf(a); m.q[2]=m.q[3]*sinf(a);
        m.q[1]*=cosf(a); m.q[3]*=cosf(a);
        out.push_back(m);
    }
    if (scenery.nchairs>0) {
        const int today=year::today();
        const bool deck_out=today>=120 && today<=272 && weather::rain()<.25f && weather::wind()<.65f;
        if (deck_out) for (int i=0;i<scenery.nchairs;++i) {
            const auto& m=scenery.chairs[i];
            if (fabsf(ex-m.p[0])+fabsf(ez-m.p[2])<180*M) out.push_back(m);
        }
    }
    if (visible[Round]) {
        add(out,Round,Round,{},w.round);
        const unsigned coat[]={colour(246,230,193),colour(130,61,35),colour(71,54,53),colour(214,148,75),colour(227,226,207)};
        const bool close=dist(scenery.base[Round].at-P{ex,0,ez})<32*M;
        for (int i=0;i<24;++i) {
            const float a=w.rank(i);
            const P h=w.horse(i), pin=h+turn({.28f,0,0},a);
            add(out,Round,Horse+i,h,a,0,coat[i%5]);
            add(out,Round,Pole,pin,a);
            if (close) add(out,Round,Crank,{pin.x,3.856f,pin.z},a,w.crank(i));
        }
        if (!w.open) add(out,Round,Rope,{-7.3f,0,0},-pi/2);
    }
    if (visible[Tower]) {
        if (!w.open) add(out,Tower,Rope,{3.947f,0,.69f},pi/2);
        if (w.mode==Down) { const float t=slide(w.age); add(out,Tower,Mat,chute(t),direction(t)); }
    }
    if (visible[Frame]) {
        const unsigned tint[]={colour(187,39,45),colour(238,166,48),colour(27,142,148),colour(51,94,169)};
        moments::rim=w.wheel;
        add(out,Frame,Rim,{0,21,0},0,w.wheel);
        const float gate=w.loading() && w.mode!=Sitting && w.mode!=Standing ? (w.mode==Enter ? 1-ease((w.age-17)/12.f) : 1.f) : 0;
        add(out,Frame,Gate,{-.795f,1.1f,2.45f},-gate*1.57f);
        if (!w.open) add(out,Frame,Rope,{0,1.1f,5.45f});
        for (int i=0;i<20;++i) {
            const float a=w.tilt(i);
            add(out,Frame,Boat,w.car(i),0,a,tint[i%4]);
            const float up=i==w.bottom() ? gate : 0;
            add(out,Frame,Bar,w.car(i)+P{-.678f*cosf(a)+1.51f*sinf(a),-1.51f*cosf(a)-.678f*sinf(a),.832f},0,a+up*1.506f);
        }
    }
    return true;
}

void passengers(std::vector<city::Person>& out) {
    const auto& w=shown;
    if (!w.open || !scenery.file || !city::people_ready()) return;
    const auto person=[&](int base,int id,P p,float yaw,int act,float walk=0,int sea=city::BeachNone) {
        if (out.size()>=city::kPeople) return;
        const auto& b=scenery.base[base];
        city::Person a{};
        static const char* const seaside[]={"youngwoman","youngman","girl","boy","woman","man"};
        const char* kind=id==0 ? "man" : seaside[(unsigned(id)*5u+3u)%6u];
        a.look=uint16_t(city::people_look(kind,9901+id*17));
        auto& s=a.now;
        const P q=b.world(p);
        s.p[0]=q.x; s.p[1]=q.y; s.p[2]=q.z; s.yaw=b.facing(yaw);
        s.act=a.before=uint8_t(act); s.since=2+w.ticks/30.f+id; s.walked=walk;
        s.beach=uint8_t(sea);
        a.was=s;
        out.push_back(a);
    };
    if (visible[Frame]) {
        person(Frame,0,{-4.44f,1.1f,4.32f},0,city::ActCounter);
        for (int j : {1,6,11,16}) {
            person(Frame,j,w.chair(j)+P{w.onWheel() && w.seat==j ? .56f : .384f,0,0},0,city::ActSit);
            if (!w.onWheel() || w.seat!=j)
                person(Frame,j+21,w.chair(j)-P{.384f,0,0},0,city::ActSit);
        }
    }
    const auto astride=[&](int i) {
        const float a=w.rank(i);
        person(Round,30+i,w.horse(i)+turn({-.083f,kSaddle,0},a),a+pi/2,city::ActSit,0,city::BeachAstride);
    };
    if (visible[Round]) for (int i=0;i<24;++i) if (w.open && w.stays(i) && !(w.mode==Mounted && w.seat==i)) astride(i);
    if (visible[Round]) for (int i : {1,11,19}) {
        const float a=w.rank(i), r=3.24f+1.42f*(i%3);
        P p=radial(r-.72f,.48f,a)+turn({.30f,0,0},a);
        const int t=w.cycle-(i%4)*34;
        if (t>=50 && t<601) {
            const float f=unit((t-50)/161.f)-unit((t-440)/161.f);
            const float rad=r-.72f+(7.81f-r+.72f)*f;
            p=radial(rad,.48f*(1-ease((rad-6.65f)/.95f)),a+.38f*ease(f*4.f));
            person(Round,30+i,p,a+.38f+(t>=440?pi:0),f<1 ? city::ActWalk : city::ActWait,f*4);
        } else astride(i);
    }
}


namespace {
enum Action { None, Ride, Leave, Climb, Slide, Board, Stand, Sit, Out, Clamber };
Action action=None;
int target=-1;
P start{}, last{};
bool hasLast=false;
float delta=0;
void begin(Mode mode) { now.mode=mode; now.age=0; }
void enter(Mode mode,P p) { start=p; begin(mode); }
void choose(int id,P p,float yaw) {
    const auto& b=plan.base[id];
    auto claim=[&](Action a,int index,P q,float reach) {
        const P d=b.world(q)-p;
        const float r=dist(d)/M;
        if (r>reach || fabsf(d.y)>M*.86f) return;
        const int key=700+a*32+index;
        actkey::claim(actkey::Vehicle,key,actkey::off_by(yaw,d.x,d.z),r);
        if (actkey::mine(actkey::Vehicle,key)) { action=a; target=index; }
    };
    if (id==Round && now.speed<.37f) {
        for (int i=0;i<24;++i) if (!now.taken(i)) {
            P q=now.horse(i); q.y=.48f;
            claim(Ride,i,q,1.29f);
        }
    } else if (id==Tower) {
        claim(Climb,0,{3.63f,0,.71f},1.64f);
        claim(Slide,0,{.43f,11.8f,1.78f},2.37f);
    } else if (id==Frame && now.loading()) claim(Board,now.bottom(),{0,1.1f,2.71f},1.44f);
}
void rebuild(P p);
}
void step(Tick& t) {
    action=None;
    if (!plan.load()) { begin(Foot); return; }
    const Base &r=plan.base[Round], &h=plan.base[Tower], &b=plan.base[Frame];
    P p={t.x,t.y,t.z};
    if (hasLast && (dist(p-last)>1800 || fabsf(p.y-last.y)>1900) && now.mode!=Foot) {
        begin(Foot);
        now.lap=-1;
    }
    const P q=b.local(p), a=r.local(p);
    const bool queue=fabsf(q.y-1.1f)<.78f && dist(q-P{0,0,2.83f})<1.78f;
    const Clock was=now;
    now.advance(open(t.hour,t.day),queue && t.free);
    delta=remainderf(now.wheel-was.wheel,tau);
    ++now.age;
    const int i=now.seat;
    if (now.mode==Foot && t.free && !t.air) {
        if (dist(a)<6.94f && fabsf(a.y-.48f)<.162f) {
            const float da=remainderf(now.round-was.round,tau);
            p=r.world(turn(a,da));
            t.yaw-=da;
            t.carried=true;
        } else if (fabsf(q.z)<1.96f && fabsf(q.x)<18.1f) {
            for (int j=0;j<20;++j) {
                const P d=q-was.chair(j);
                if (dist(d)<1.09f && fabsf(d.y)<.16f) {
                    p=b.world(now.chair(j)+d);
                    t.carried=true;
                    break;
                }
            }
            for (float z : {-1.7f,1.7f}) if (fabsf(z-q.z)<.28f) {
                const float y=q.y-21.12f, angle=atan2f(y,q.x)-was.wheel;
                const float radius_=sqrtf(q.x*q.x+y*y);
                if (fabsf(radius_-17.5f)<.25f || fabsf(radius_-16)<.25f ||
                    (radius_<17.6f && radius_*fabsf(remainderf(angle,pi/10))<.18f)) {
                    p=b.world({q.x*cosf(delta)-y*sinf(delta),21.12f+y*cosf(delta)+q.x*sinf(delta),z});
                    t.carried=true;
                }
            }
        }
        if (now.open) {
            if (dist(a)<9) choose(Round,p,t.yaw);
            if (dist(h.local(p))<7) choose(Tower,p,t.yaw);
            if (queue) choose(Frame,p,t.yaw);
        }
    }
    const auto fix=[&](const Base& base,P pos,float yaw) {
        p=base.world(pos);
        t.yaw=base.facing(yaw);
        t.lock=true;
    };
    if (now.mode!=Foot) actkey::within(actkey::Vehicle,699);
    switch (now.mode) {
    case Foot: break;
    case Mounted: {
        const float rank=now.rank(i);
        P horse=now.horse(i)+turn({-.083f,0,0},rank);
        fix(r,horse,rank+pi/2);
        action=Leave;
        break;
    }
    case Cut:
        if (now.age<5) fix(h,start,-pi/2);
        else {
            fix(h,{.7f,11.8f,1.7f},-.55f);
            if (now.age>=10) begin(Top);
        }
        break;
    case Top:
        fix(h,{.7f,11.8f,1.7f},-.55f);
        action=Slide;
        break;
    case Down: {
        const float u=slide(now.age);
        fix(h,chute(u),direction(u));
        if (now.age>=265) { t.flourish=t.jump; begin(Foot); }
        break;
    }
    case Enter: {
        const float f=ease(now.age/27.f);
        fix(b,start*(1-f)+now.chair(i)*f,pi*(1-f));
        if (now.age>=28) begin(Sitting);
        break;
    }
    case Sitting:
    case Standing: {
        const bool stand=now.mode==Standing;
        if (now.lap==20 && now.loading()) {
            action=Out;
            if (now.wait<=34) enter(Exit,now.chair(i));
        } else action=stand ? (t.jump ? Sit : Clamber) : Stand;
        fix(b,now.chair(i)+P{0,0,stand?.598f:0},0);
        break;
    }
    case Dismount: {
        const float rank=now.rank(i);
        fix(r,radial(3.24f+1.42f*(i%3)+(i%3==2?.619f:.708f),.48f,rank),rank+pi/2);
        begin(Foot);
        break;
    }
    case OnRim: {
        P grip=now.car(i);
        grip.z=1.7f; grip.y+=.12f;
        fix(b,grip,pi);
        begin(Foot);
        break;
    }
    case Exit: {
        const float f=ease(now.age/26.f);
        fix(b,start*(1-f)+P{0,1.1f,3.351f}*f,0);
        if (now.age>=26) { now.lap=-1; begin(Foot); }
        break;
    }
    }
    if (t.carried || t.lock) { t.x=p.x; t.y=p.y; t.z=p.z; }
    hasLast=true; last=p;
    rebuild(p);
    organX.store(r.at.x); organZ.store(r.at.z);
    music.store(unit(now.speed*5));
    const std::lock_guard<std::mutex> keep(lock);
    picture=now;
}

bool aboard() { return now.mode!=Foot; }
float dark() { return now.mode==Cut ? unit(1.5f-fabsf(now.age-5.f)*.34f) : 0; }
float organ(const float* p) {
    if (music.load()<0 || fabsf(p[0]-organX.load())>500 || fabsf(p[2]-organZ.load())>500) return -1;
    return music.load();
}
#include "city_rides.inl"
const uint32_t* motion() {
    return now.mode==Mounted || now.mode==Down ? seats[now.mode==Down][now.age%120] : nullptr;
}
Pose pose() {
    const float f=float(now.age%120);
    if (now.mode==Mounted) return {"ride.astride",f,131,true};
    if (now.mode==Down) return {"ride.mat",f,66,false};
    if (now.mode==Sitting) return {"inn.sit", (std::min)(44.f,now.age*2.2f),244,false};
    if (now.mode==Enter || now.mode==Exit) return {"stage.stride",float(now.age),0,false};
    return {nullptr,0,0,false};
}
bool offer(bool use,bool korean,std::wstring& words) {
    if (aboard()) {
        if (!actkey::mine(actkey::Vehicle,699)) return true;
    } else if (!action || !actkey::mine(actkey::Vehicle,700+action*32+target)) return false;
    static const wchar_t* const en[]={L"",L"{use} Get on",L"{use} Get off",L"{use} Climb to the top",L"{use} Slide down",
        L"{use} Take a ride",L"{use} Stand up",L"{use} Sit down",L"{use} Get off",L"{use} Climb onto the rim"};
    static const wchar_t* const ko[]={L"",L"{use} \ud0c0\uae30",L"{use} \ub0b4\ub9ac\uae30",L"{use} \uaf2d\ub300\uae30\ub85c \uc62c\ub77c\uac00\uae30",L"{use} \ubbf8\ub044\ub7fc\ud2c0 \ud0c0\uae30",
        L"{use} \uad00\ub78c\ucc28 \ud0c0\uae30",L"{use} \uc77c\uc5b4\uc11c\uae30",L"{use} \uc549\uae30",L"{use} \ub0b4\ub9ac\uae30",L"{use} \ubc14\ud034\ub85c \uc62c\ub77c\uac00\uae30"};
    words=korean ? ko[action] : en[action];
    if (!use || action==None) return true;
    switch (action) {
    case Ride: now.seat=target; begin(Mounted); break;
    case Leave: begin(Dismount); break;
    case Climb: enter(Cut,plan.base[Tower].local(last)); break;
    case Slide: begin(Down); break;
    case Board:
        now.seat=target; now.lap=0; now.wait=(std::max)(now.wait,36);
        enter(Enter,plan.base[Frame].local(last));
        break;
    case Stand: begin(Standing); break;
    case Sit: begin(Sitting); break;
    case Out: enter(Exit,now.chair(now.seat)); break;
    case Clamber: begin(OnRim); now.lap=-1; break;
    default: break;
    }
    action=None; words.clear();
    return true;
}

namespace {
// The same outlines answer sweeps, headroom, rays, feet and grabs. Group
// them by height so a query at the wicket needn't visit the whole wheel.
struct Piece { Solid o; float x0,z0,x1,z1; };
struct Rack {
    Piece pieces[1050];
    int count=0;
    int row[24][256]={}, size[24]={};
    Base b;
    int band(float y) const { return (std::max)(0,(std::min)(23,int((y-b.at.y)/(M*2)))); }
    void reset(const Base& base) {
        b=base; count=0;
        for (int& n:size) n=0;
    }
    void put(P p,float a,float w,float d,float low,float high,int mat=cityphys::STEEL) {
        if (count>=1050) return;
        Piece& part=pieces[count];
        Solid& o=part.o;
        o.low=b.at.y+low*b.m; o.high=b.at.y+high*b.m;
        o.kind=cityphys::BUILDING; o.index=-200001-count; o.matter=uint8_t(mat);
        const P c=b.world(p);
        if (!d) {
            o.n=1; o.r=w*b.m; o.x[0]=c.x; o.z[0]=c.z;
            part.x0=c.x-o.r; part.x1=c.x+o.r; part.z0=c.z-o.r; part.z1=c.z+o.r;
        } else {
            const float ang=a+b.angle;
            const float u=cosf(ang)*b.m,v=sinf(ang)*b.m;
            o.n=4; o.r=0;
            for (int k=0;k<4;++k) {
                const float x=(k<2?-w:w), z=(k==1 || k==2?d:-d);
                o.x[k]=c.x+x*u+z*v; o.z[k]=c.z+x*v-z*u;
                o.cover[k]=-1e9f;
            }
            cityphys::walls::normals(o);
            const float hw=fabsf(u*w)+fabsf(v*d), hd=fabsf(u*d)+fabsf(v*w);
            part.x0=c.x-hw; part.x1=c.x+hw; part.z0=c.z-hd; part.z1=c.z+hd;
        }
        for (int k=band(o.low);k<=band(o.high);++k)
            if (size[k]<256) row[k][size[k]++]=count;
        ++count;
    }
    void line(P a,P end,float w,float bottom,float top) {
        P v=end-a;
        put((a+end)*.5f,atan2f(v.x,v.z),w,dist(v)*.5f+.014f,(std::min)(a.y,end.y)+bottom,(std::max)(a.y,end.y)+top);
    }
    void disc(float r,float y,float top) { put({},0,r,0,y,top,cityphys::WOOD); }
} fixed[3], deck, ferris;
bool built=false;
void build() {
    auto& r=fixed[Round];
    auto& h=fixed[Tower];
    auto& w=fixed[Frame];
    r.reset(plan.base[Round]); h.reset(plan.base[Tower]); w.reset(plan.base[Frame]);
    r.disc(7.22f,0,.24f); r.disc(6.88f,.24f,.48f);
    r.disc(1.81f,.48f,4.24f); r.disc(7.06f,4.22f,5.1f);
    for (int i=0;i<12;++i) r.disc(6.94f-i*.5f,5.1f+i*.19f,5.29f+i*.19f);
    for (int i=0;i<24;++i) h.disc(radius(i*.492f),i*.492f,(i+1)*11.8f/24);
    h.put({3.21f,0,0},0,.296f,1.63f,0,2.63f);
    h.put({3.33f,0,0},0,.35f,1.79f,2.63f,3.42f);
    h.put({4.24f,0,-.846f},0,.67f,.49f,0,.71f);
    for (int i=0;i<180;++i) {
        const float a=-5*pi*i/180, z=-5*pi*(i+1)/180;
        const P u=chute(i/180.f), v=chute((i+1)/180.f);
        h.line(u,v,.621f,-.13f,.016f);
        h.line(u+radial(.613f,0,a),v+radial(.613f,0,z),.063f,0,.47f);
        if (i%6==5) h.put(u,0,.076f,0,u.y-1.12f,u.y-.08f);
    }
    h.put({2.23f,0,-3.685f},0,2.23f,.64f,0,.22f);
    for (int s : {-1,1}) h.put({2.23f,0,-3.685f+s*.62f},0,2.23f,.057f,.22f,.64f);
    h.put({4.43f,0,-3.685f},0,.17f,.65f,.22f,.89f);
    for (int i=0;i<28;++i) {
        const float a=tau*.708f*i/28,b=tau*.708f*(i+1)/28;
        h.line(radial(2.29f,11.8f,a),radial(2.29f,11.8f,b),.649f,-.206f,0);
        h.line(radial(2.85f,11.8f,a),radial(2.85f,11.8f,b),.049f,0,1.12f);
    }
    h.disc(3.056f,14.04f,14.26f);
    h.disc(1.82f,14.26f,15.18f);
    h.disc(.81f,15.18f,16.3f);
    w.put({},0,7,5.6f,0,1.1f,cityphys::WOOD);
    for (int j=0;j<7;++j) w.put({0,0,7.55f-.3f*j},0,1.6f,.15f,0,1.1f*(j+1)/7,cityphys::WOOD);
    w.put({-4.476f,0,4.06f},0,1.25f,1.051f,1.1f,3.78f);
    w.put({0,0,-5.6f},0,7,.052f,1.1f,2.2f);
    for (int s : {-1,1}) {
        w.put({s*.805f,0,3.94f},0,.053f,1.54f,1.1f,2.11f);
        w.put({s*3.86f,0,2.45f},0,3.06f,.061f,1.1f,2.11f);
        w.put({s*4.3f,0,5.6f},0,2.7f,.056f,1.1f,2.2f);
        w.put({s*6.94f,0,0},0,.084f,5.6f,1.1f,2.2f);
        w.put({0,0,s*4.21f},0,4.61f,.18f,9.48f,9.84f);
        for (int leg : {-1,1}) {
            w.put({leg*8.f,0,s*4.86f},0,1.21f,.91f,0,.81f);
            for (int j=0;j<31;++j) {
                const float f=(j+.5f)/31;
                w.put({leg*(7.85f-7.8f*f),0,s*(4.86f-1.26f*f)},0,.86f-.31f*f,.22f,j*21.f/31,(j+1)*21.f/31);
            }
        }
    }
    w.put({},0,.92f,4.4f,20.15f,21.92f);
    built=true;
}
void rebuild(P p) {
    if (!built) build();
    auto& r=deck;
    auto& w=ferris;
    r.reset(plan.base[Round]); w.reset(plan.base[Frame]);
    if (dist(p-r.b.at)<44*M) {
        for (int i=0;i<24;++i) {
            const P q=now.horse(i);
            const float a=now.rank(i);
            r.put(q,a,.676f,.215f,q.y-.316f,q.y+.284f,cityphys::WOOD);
            r.put(q+turn({.745f,0,0},a),a,.334f,.136f,q.y+.105f,q.y+.86f,cityphys::WOOD);
            r.put(q+turn({.28f,0,0},a),a,.069f,0,.48f,4.27f);
            r.put(q,a,1.056f,.151f,q.y-.651f,q.y-.172f,cityphys::WOOD);
        }
        if (!now.open) {
            r.put({-7.3f,0,0},0,.043f,.87f,0,1.1f);
            const Base& t=plan.base[Tower];
            r.put(r.b.local(t.world({3.947f,0,.69f})),0,.063f,.99f,0,1.24f);
        }
    }
    if (dist(p-w.b.at)>60*M) return;
    if (!now.loading() || now.mode==Sitting) w.put({0,0,2.45f},0,.794f,.056f,1.1f,2.05f);
    if (!now.open) w.put({0,0,5.45f},0,.85f,.04f,1.1f,2.17f);
    for (int i=0;i<20;++i) {
        P c=now.car(i), q=now.chair(i); q.z=0;
        w.put(q,0,1.06f,0,q.y-.184f,q.y);
        w.put(q+P{0,0,-.33f},0,.825f,.253f,q.y,q.y+.474f);
        w.put(c,0,1.31f,0,c.y-.52f,c.y-.19f);
        w.put(c,0,.106f,1.73f,c.y-.096f,c.y+.11f);
        for (int s : {-1,1}) w.put(q+P{.906f*s,0,0},0,.132f,.679f,q.y,q.y+.66f);
        w.put(q+P{0,0,-.87f},0,.671f,.122f,q.y,q.y+.65f);
        if (!now.loading() || i!=now.bottom()) w.put(q+P{0,0,.839f},0,.71f,.06f,q.y+.623f,q.y+.796f);
        const float a=now.angle(i);
        const P spoke={cosf(a),sinf(a),0};
        for (int s : {-1,1}) {
            for (float rim : {16.f,17.5f}) for (int j=0;j<4;++j) {
                const float f=a+pi*j/40, g=f+pi/40;
                w.line({rim*cosf(f),21+rim*sinf(f),1.7f*s},{rim*cosf(g),21+rim*sinf(g),1.7f*s},.113f,-.12f,.12f);
            }
            for (int j=0;j<12;++j) {
                const auto at=[&](float u) { return P{0,21,s*(2.648f-.948f*u)}+spoke*(17.5f*u); };
                w.line(at(j/12.f),at((j+1)/12.f),.106f,-.086f,.086f);
            }
        }
    }
}
}
void near_by(float x0,float z0,float x1,float z1,float low,float high,void* state,Visit fn) {
    if (!built) return;
    for (const Rack* r : {&fixed[0],&fixed[1],&fixed[2],&deck,&ferris}) {
        const float d=(r==&fixed[Frame] || r==&ferris ? 21.f : 17.f)*M;
        const P p=r->b.at;
        if (!r->count || x0>p.x+d || x1<p.x-d || z0>p.z+d || z1<p.z-d || high<p.y || low>p.y+M*40) continue;
        const int first=r->band(low), lastBand=r->band(high);
        for (int j=first;j<=lastBand;++j) for (int k=0;k<r->size[j];++k) {
            const Piece& a=r->pieces[r->row[j][k]];
            if (a.x0>x1 || a.x1<x0 || a.z0>z1 || a.z1<z0 || a.o.high<low || a.o.low>high) continue;
            if (j==first || r->band(a.o.low)==j) fn(state,a.o);
        }
    }
}

namespace {
constexpr unsigned wheelOwner=0x7fffa103u;
}
int holds(city::climb::Point p,city::climb::Hold* h,int room) {
    if (!built || !room) return 0;
    using namespace city::climb;
    int n=0;
    const P here={p.x,p.y,p.z};
    const auto grip=[&](const Base& base,P a,P b,float facing_,int kind,unsigned owner=~0u) {
        if (n>=room) return;
        a=base.world(a); b=base.world(b);
        P d=(a+b)*.5f-here;
        if (dist(d)>2300 || fabsf(d.y)>2300) return;
        const float yaw=base.facing(facing_);
        if (kind==Ladder && a.y>b.y) std::swap(a,b);
        if (kind==Ledge && (b.x-a.x)*cosf(yaw)-(b.z-a.z)*sinf(yaw)>0) std::swap(a,b);
        h[n++]={{a.x,a.y,a.z},{b.x,b.y,b.z},sinf(yaw),cosf(yaw),uint16_t(kind),city::climb::Top|city::climb::Sound,340,owner};
    };
    const auto& w=plan.base[Frame];
    if (dist(w.at-here)<24*M) {
        const P q=w.local(here);
        const float s=q.z>0?1.f:-1.f, yaw=s>0?0:pi;
        for (int j=0;j<20;++j) {
            const float a=now.angle(j);
            const P v={cosf(a),sinf(a),0};
            auto at=[&](float r) { return P{0,21,s*(2.81f-.948f*r/17.5f)}+v*r; };
            for (float r : {16.f,17.5f}) {
                P u={r*cosf(a),21.12f+r*sinf(a),1.841f*s};
                const float b=a+pi/10;
                grip(w,u,{r*cosf(b),21.12f+r*sinf(b),1.841f*s},yaw,fabsf(cosf(a+.157f))>.69f ? Ladder : Ledge,wheelOwner);
            }
            for (int i=0;i<4;++i) grip(w,at(1.5f+i*4),at(5.5f+i*4),yaw,fabsf(v.y)>.57f ? Ladder : Ledge,wheelOwner);
        }
    }
    const auto& t=plan.base[Tower];
    if (dist(t.at-here)<10*M) {
        for (int i=0;i<60;++i) {
            const float a=-5*pi*i/60,b=-5*pi*(i+1)/60;
            grip(t,chute(i/60.f)+radial(.67f,.484f,a),chute((i+1)/60.f)+radial(.67f,.484f,b),(a+b)*.5f,Ledge);
        }
        for (int i=0;i<16;++i) {
            const float a=tau*i/16,b=tau*(i+1)/16;
            grip(t,radial(3.06f,14.22f,a),radial(3.06f,14.22f,b),(a+b)*.5f,Ledge);
        }
    }
    return n;
}
void follow(city::climb::Grip& g,city::climb::Point& p) {
    if (g.h.owner!=wheelOwner || delta==0) return;
    const auto& w=plan.base[Frame];
    const auto shift=[&](city::climb::Point& a) {
        P q=w.local({a.x,a.y,a.z});
        const float x=q.x,y=q.y-21;
        q=w.world({x*cosf(delta)-y*sinf(delta),21+x*sinf(delta)+y*cosf(delta),q.z});
        a={q.x,q.y,q.z};
    };
    shift(g.at); shift(g.h.a); shift(g.h.b); shift(p);
}
#ifndef RIDES_VIEW
template<class T> static T& field(uint8_t* it,unsigned index) { return *reinterpret_cast<T*>(it+index); }
void control(uint8_t* it,bool free) {
    if (!it) return;
    auto& x=field<int32_t>(it,tr1::ITEM_POS_X);
    auto& y=field<int32_t>(it,tr1::ITEM_POS_Y);
    auto& z=field<int32_t>(it,tr1::ITEM_POS_Z);
    auto& yaw=field<int16_t>(it,tr1::ITEM_ROT_Y);
    auto& flags=field<uint16_t>(it,tr1::ITEM_FLAGS);
    if (field<int16_t>(it,tr1::ITEM_HITPOINTS)<=0) { begin(Foot); free=false; }
    static int32_t lx=0,lz=0;                               // where it left her: set down elsewhere since then, she is off it
    static bool sat=false;
    if (sat && std::hypot(float(x-lx),float(z-lz))>3000) begin(Foot);
    Tick t{float(x-city::kX*1024),float(2560-y),float(z-city::kZ*1024),yaw*(tau/65536),year::hour(),year::today(),
           free,(flags&tr1::ITEM_AIRBORNE)!=0,(*reinterpret_cast<uint32_t*>(g_base+tr1::RVA_INPUT_FLAGS)&tr1::IN_JUMP)!=0};
    step(t);
    sat=t.lock;
    if (!t.lock && !t.carried) return;
    x=int32_t(lroundf(t.x))+city::kX*1024; y=2560-int32_t(lroundf(t.y)); z=int32_t(lroundf(t.z))+city::kZ*1024;
    yaw=int16_t(lroundf(t.yaw*(65536/tau)));
    lx=x; lz=z;
    if (!t.lock) return;
    const int16_t anim=t.flourish ? tr1::ANIM_FALL_FORWARD : tr1::ANIM_STOP;
    uint8_t* rec=*reinterpret_cast<uint8_t**>(g_base+tr1::RVA_ANIMS_PTR)+anim*tr1::ANIM_STRIDE;
    field<int16_t>(it,tr1::ITEM_ANIM)=anim;
    field<int16_t>(it,tr1::ITEM_FRAME)=field<int16_t>(rec,tr1::ANIM_FIRST_FRAME);
    field<int16_t>(it,tr1::ITEM_STATE)=field<int16_t>(it,tr1::ITEM_GOAL)=field<int16_t>(rec,tr1::ANIM_STATE);
    field<int16_t>(it,tr1::ITEM_SPEED)=t.flourish ? 43 : 0;
    field<int16_t>(it,tr1::ITEM_FALL_SPEED)=t.flourish ? -76 : 0;
    flags=uint16_t((flags&~tr1::ITEM_AIRBORNE) | (t.flourish ? tr1::ITEM_AIRBORNE : 0));
}
#endif
} }
