// JOY wonder. One collection each hour, a passenger in a back garden,
// and things that get away from you. Times in ticks, places in city units.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "wonders.h"
#include "city_people.h"
#include "city_traffic.h"
#include "city_walls.h"
#include "city_physics.h"
#include "city_folk_joy.h"
#include <mutex>
#ifndef WONDER_OFFLINE
#include "action_key.h"
#include "city_sound.h"
#include "feelsound.h"
#include "kept_file.h"
#include "lara_moves.h"
#endif

namespace trmod { namespace wonders {
namespace {
using namespace city;
using toys::P;
constexpr float M=434, pi=3.14159265f;
P operator+(P a,P b) { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
P operator-(P a,P b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
P operator*(P a,float b) { return {a.x*b,a.y*b,a.z*b}; }
P up(float h) { return {0,h*M,0}; }
P along(float yaw) { return {sinf(yaw),0,cosf(yaw)}; }
P right(P a) { return {a.z,0,-a.x}; }
P block(float u,float v,float h=0) { return {1024*u,M*h,1024*v}; }
float dot(P a,P b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
float len(P p) { return sqrtf(dot(p,p)); }
float flat(P p) { return hypotf(p.x,p.z); }
float angle(P a) { return atan2f(a.x,a.z); }
P unit(P p) { return p*(1/fmaxf(1,len(p))); }
float clip(float t) { return fminf(1,fmaxf(0,t)); }
float ease(float t) { t=clip(t); return t*t*(3-2*t); }
P mix(P a,P b,float t) { return a+(b-a)*clip(t); }
P vec(const float* p) { return {p[0],p[1],p[2]}; }
P ground(P p) { p.y=cityphys::ground(p.x,p.y+160,p.z); return p; }
bool close(P a,P b,float radius,float height=2) { return fabsf(a.y-b.y)<height*M && flat(a-b)<radius*M; }
struct Part { char name[16]; unsigned mesh,tint; P p; float yaw; };
static_assert(sizeof(Part)==40,"fit_j_wonder");
struct Actor { Person body{}; bool live=false, show=false; };
struct Mail {
    int tick=-1, hour=-1, won=0;
    bool entered=false, driving=false;
    float gate=0,yaw=0,clock=0;
    P van;
};
struct Seat { float a=0, speed=0; bool brushed=false; };
struct Garden {
    Seat swing[2];
    int seat=-1, day=0, gifts=0, change=0, retry=0;
    bool carrying=false,dirty=false,loaded=false;
    P from;
};
struct World {
    const Part* parts=nullptr;
    size_t count=0;
    toys::Table table;
    P her,face;
    int age=0,day=0;
    bool walk=false,action=false;
    int contact=-1;
    struct Prints {
        int out=-1, back=-1, wiped=0;
        bool racing=false, won=false, returning=false;
        float distance=0;
    } coal;
    int wash=-1,boarded=0,ridden=0,transfer=-1;
    P stepFrom;
    float across=0;
    struct Round {
        int age=-1, touches=0, rest=0;
        P at,velocity;
        float spin=0;
    } wheel;
    struct Bird { int age=-1; bool followed=false; P at; } bird;
    struct Fleet { int age=-1, lead=-1; float phase=0; } fleet;
    int mailBelt=-1, cards=-1, kept=-1, dropped=0;
    P coat, landing;
    struct Fetch { int age=-1; P start, end, ball, dog; bool thrown=false,ready=false; } dog;
    const uint8_t* surface=nullptr;
    unsigned width=0; // JOY grid
    Garden yard;
    Mail mail;
    int flight=-1, caught=-1;
    bool delivered=false;
    P cap;
    Actor cast[6];
    cityphys::walls::Outline solid[12]{};
    int solids=0;
} w;
struct Frame { Moving parts[120]; int n=0; } stage,shown;
std::mutex lock;
const Part& part(const char* name) {
    for (size_t i=0;i<w.count;++i) if (!strcmp(w.parts[i].name,name)) return w.parts[i];
    static const Part empty{};
    return empty;
}
P site(const char* name) { return part(name).p; }
void put(const char* name,P p,float yaw=0,float pitch=0,float roll=0,float scale=1) {
    if (stage.n>=120 || scale<=0) return;
    const auto& r=part(name);
    if (!r.name[0]) return;
    const float a=sinf(yaw*.5f),b=cosf(yaw*.5f),c=sinf(pitch*.5f),d=cosf(pitch*.5f),e=sinf(roll*.5f),f=cosf(roll*.5f);
    stage.parts[stage.n++]={{p.x,p.y,p.z},{b*c*f+a*d*e,a*d*f-b*c*e,b*d*e-a*c*f,b*d*f+a*c*e},
                           r.mesh,r.tint,0x776f6e,0,scale};
}
void sound(const char* name,P at,float force=.7f) {
#ifndef WONDER_OFFLINE
    float p[]={at.x,at.y,at.z};
    if (!feelsound::reply(name,force,p)) citysound::play(name,p,force);
#else
    (void)name; (void)at; (void)force;
#endif
}
void box(P a,P b,float half,float high,int id) {
    auto& o=w.solid[w.solids++];
    o={};
    P r=right(unit(b-a))*(half*M);
    for (P p:{a+r,b+r,b-r,a-r}) {
        o.x[o.n]=p.x; o.z[o.n]=p.z; o.cover[o.n++]=-1e9f;
    }
    o.low=a.y; o.high=a.y+high*M; o.kind=cityphys::BUILDING;
    o.index=-600000-id; o.matter=cityphys::STEEL;
    cityphys::walls::normals(o);
}
void person(int i,const char* dress,P p,float yaw,Act act,bool pleased=false) {
    Actor& a=w.cast[i];
    auto& b=a.body;
    PersonState q{};
    q.p[0]=p.x; q.p[1]=p.y; q.p[2]=p.z; q.yaw=yaw;
    q.act=act; q.manner=MannerPlain;
    if (pleased) { q.mien=MienJoy; q.felt=212; }
    if (!a.live) {
#ifndef WONDER_OFFLINE
        b.look=uint16_t(people_look(dress,2307+313*i));
        b.wears=people_wears(b.look,443+i);
#else
        (void)dress;
#endif
        b.now=q;
    }
    if (q.act!=b.now.act || !a.live) { b.before=b.now.act; b.before_manner=b.now.manner; }
    else q.since=b.now.since+1.f/30;
    const float dist=flat(p-vec(b.now.p));
    q.walked=b.now.walked+(act==ActRun || act==ActWalk?dist/M:0);
    b.was=dist<180?b.now:q; b.now=q;
    a.show=true;
}
struct Mark { float t,u,v; };
template<size_t N> P route(const Mark (&path)[N],float t,float& yaw) {
    size_t i=1;
    while (i<N-1 && path[i].t<t) ++i;
    const Mark a=path[i-1],b=path[i];
    P from=block(a.u,a.v),to=block(b.u,b.v);
    yaw=angle(to-from);
    return ground(mix(from,to,(t-a.t)/(b.t-a.t)));
}
void collection(float hour,std::vector<traffic::Obstacle>& seen,const traffic::Traffic* cars) {
    Mail& m=w.mail;
    const P a=site("south"),b=site("boards"),c=site("north"),hinge=site("wicket");
    if (flat(w.her-b)>80*M) { m.tick=-1; m.driving=false; return; }
    for (P p:{a,b,c}) {
        if (p.z!=b.z) {
            put(p.z==a.z?"south":"north",p,-1.5f);
            box(p-P{98,0,0},p+P{98,0,0},.24f,1.51f,p.z==a.z?0:1);
        }
        put("plate",p+up(.81f)+P{110,0,0},-pi*.5f);
    }
    const int slot=w.day*24+int(hour);
    if (m.tick<0 && w.walk && m.hour!=slot && hour>=8 && hour<19 &&
        (close(w.her,c,12) || close(w.her,b,8))) {
        m={}; m.hour=slot; m.tick=0;
    }
    // South on the left, back to the sorting yard on foot. He collects
    // from three boxes. Her route home from the third can be anything.
    static constexpr Mark foot[]={
        {0,324.72f,101.04f},{4,324.72f,101.04f},{7,324.96f,97},
        {11,324.99f,91.4f},{14,323.42f,87.67f},{16.5f,323.42f,87.67f},
        {20,324.25f,83.1f},{22,324.27f,80.54f},{25,323.92f,76.32f},{27,323.92f,76.32f},
        {30,324.27f,80.54f},{32,324.25f,83.1f},{38,324.99f,91.4f},
        {42,324.96f,97},{45,324.72f,101.04f},{46.4f,325.25f,102.77f},{48.7f,326.52f,105.08f}};
    static constexpr Mark road[]={
        {0,320.06f,110},{3,321.24f,101.2f},{5,321.24f,101.2f},{7,320.59f,97.5f},
        {11,320.89f,90.1f},{13,321.91f,87.68f},{17,321.91f,87.68f},
        {19,321.15f,85.16f},{22,321.39f,79.7f},{24,322.25f,76.45f}};
    if (m.tick>=0) {
        const int tick=m.tick++;
        const float t=tick/30.f;
        if (t<30 || (m.driving && close(w.her,m.van,35))) {
            float yaw;
            P v=route(road,m.clock,yaw);
            if (!m.driving) m.yaw=yaw;
            P axis=along(m.yaw);
            // A queue or a pedestrian can cost him the race.
            bool wait=false;
            auto inWay=[&](P p,float gap) {
                P d=p-v;
                return flat(d)<gap && dot(d,axis)>0 && fabsf(dot(d,right(axis)))<1.88f*M;
            };
            if (close(w.her,v,3.45f) && inWay(w.her,3.45f*M)) wait=true;
#ifndef WONDER_OFFLINE
            if (cars) for (int i=0;i<cars->size() && !wait;++i) {
                const auto& other=(*cars)[i];
                if (other.doing==traffic::Nothing || fabsf(other.now.y-v.y)>700) continue;
                const auto& shape=traffic::shape(other.kind);
                wait=inWay({other.now.x,0,other.now.z},3.2f*M+.5f*shape.base+shape.rear);
            }
#else
            (void)cars;
#endif
            if (!wait || !m.driving) {
                if (flat(v-m.van)>1) m.yaw+=.12f*remainderf(yaw-m.yaw,2*pi);
                m.clock=fminf(24,m.clock+1.f/30);
            } else v=m.van;
            const P d=m.driving?(v-m.van)*30:P{};
            m.van=v; m.driving=true;
            axis=along(m.yaw);
            put("van",v,m.yaw+pi);
            box(v-axis*875,v+axis*875,.82f,1.76f,2);
            seen.push_back({v.x,v.z,m.yaw,d.x,d.z,365,904,904,0,0x75300001u});
        } else m.driving=false;
        if (w.walk) {
            if (t<7 && (close(w.her,c,5) || close(w.her,block(321.24f,101.2f),4))) m.entered=true;
            if (close(w.her,b,3) || close(w.her,block(321.91f,87.68f),2.8f)) {
                if (m.entered && t>=4 && t<16 && (t<14 || m.clock<13)) m.won|=1;
                if (t>=8 && t<19) m.entered=true;
            }
            if (m.entered && t>=16 && t<27 && (t<25 || m.clock<24) &&
                (close(w.her,a,3) || close(w.her,block(322.25f,76.45f),2.8f))) m.won|=2;
            if (t>=27 && t<32 && close(w.her,a,4)) m.entered=true;
            if (m.entered && t>=35 && t<48.7f && close(w.her,hinge,3)) m.won|=4;
        }
        if (tick==120 || tick==495 || tick==810) sound("clank",tick==120?c:tick==495?b:a);
        float yaw;
        P p=route(foot,t,yaw);
        Act act=ActRun;
        if (t<4 || (t>=14 && t<16.5f) || (t>=25 && t<27)) {
            act=ActReach; yaw=angle((t<4?c:t<16.5f?b:a)-p);
        } else if (t>=48.7f) {
            yaw=pi;
            act=m.won?(t<50?ActNudge:t<53?ActLetsThrough:ActLean):ActSortKeys;
        }
        if (t>=48.7f && m.won && m.gate<1) {
            if (m.gate==0) sound("creak",hinge);
            m.gate=clip(m.gate+1.f/27);
        }
        person(0,"postman",p,yaw,act,m.won && t>48);
        put("satchel",p+right(along(yaw))*111+up(.96f),yaw,.04f,act==ActRun?.06f*sinf(t*11):0);
        if (t>=58 && (!close(w.her,p,18) || slot!=m.hour) && !m.driving) m.tick=-1;
    }
    const float turn=-ease(m.gate)*1.5f;
    put("wicket",hinge,turn);
    box(hinge,hinge+right(along(turn))*(2.04f*M),.045f,1.28f,3);
}

void sweep() {
    const P start=site("peg"),end=site("rung"),owner=site("sweep");
    if (flat(start-w.her)>58*M) { w.flight=-1; w.delivered=false; w.caught=-1; return; }
    put("peg",start);
    if (w.flight<0 && w.walk && close(w.her,start,3.4f,3.4f)) {
        w.flight=0; w.caught=-1; w.delivered=false;
        sound("hit_cloth",start);
    }
    const float t=w.flight/30.f;
    const P hand=owner+up(1.19f)+P{0,0,195};
    float roll=0,pitch=0,yaw=.2f;
    P p=start;
    if (t>=0) {
        ++w.flight;
        const float s=clip((t-.6f)/6.6f);
        p=mix(start,end,s)+up(8.4f*sinf(s*pi)+.52f*sinf(6*pi*s))+P{0,0,-300*sinf(s*pi)};
        roll=.54f*sinf(t*7); pitch=.23f*sinf(t*4); yaw=t*3;
        if (t>7.2f && t<15) { p=end; roll=.21f; yaw=.2f; pitch=.68f; }
        if (t>=15) {
            float f=clip((t-15)*.12f);
            p=mix(end,hand,f)+P{330*sinf(5*pi*f),0,-560*sinf(pi*f)};
        }
        if (w.caught<0 && w.walk && t>1.5f && t<23 && close(w.her+up(1.42f),p,1.38f,1.28f)) {
            w.caught=w.flight;
            sound("hit_cloth",p);
        }
        if (w.caught>=0 && !w.delivered) {
            p=mix(w.cap,w.her+up(1.17f)+w.face*173,.32f);
            roll=.11f; pitch=0; yaw=angle(w.face);
            if (close(w.her,owner,1.8f,1.3f)) { w.delivered=true; sound("hit_cloth",hand); }
        }
        if (w.delivered || (t>=23.34f && w.caught<0)) {
            w.delivered=true;
            p=mix(w.cap,owner+up(1.71f),.18f); pitch=roll=0; yaw=pi;
        }
        if ((t>65 && !close(w.her,owner,12)) || w.her.y<35*M) {
            w.flight=-1; w.delivered=false; w.caught=-1;
        }
    }
    w.cap=p;
    put("cap",p,yaw,pitch,roll,1.18f);
    const bool ready=t>7 && (w.caught<0 || close(w.her,owner,7,7));
    person(1,"cleaner.m",owner,0,w.delivered?ActTipCap:ready?ActServe:ActWarmCup,w.caught>=0);
}

#if !defined(WONDER_OFFLINE) && !defined(WONDER_PREVIEW)
std::wstring gardenFile;
void remember(Garden& g) {
    struct Parcel { char tag[4]; int seat,day,gifts; };
    if (!g.loaded) {
        g.loaded=true;
        wchar_t root[MAX_PATH];
        const DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",root,MAX_PATH);
        if (!n || n>=MAX_PATH-40) return;
        gardenFile=std::wstring(root)+L"\\TRR\\Kingsmere-garden.bin";
        std::vector<uint8_t> bytes;
        auto inspect=[](const std::vector<uint8_t>& data) {
            if (data.size()!=sizeof(Parcel)) return kept::Broken;
            if (memcmp(data.data(),"YRD1",4)) return kept::Later;
            Parcel p;
            memcpy(&p,data.data(),sizeof p);
            return unsigned(p.seat)<2 && unsigned(p.day)<365 && unsigned(p.gifts)<=3?kept::Whole:kept::Broken;
        };
        const auto found=kept::read(gardenFile,bytes,128,inspect);
        if (found==kept::NotOurs) gardenFile.clear();
        if (found==kept::Good) {
            Parcel p;
            memcpy(&p,bytes.data(),sizeof p);
            g.seat=p.seat; g.day=p.day; g.gifts=p.gifts;
        }
    }
    if (g.dirty && !gardenFile.empty() && --g.retry<=0) {
        Parcel p={{'Y','R','D','1'},g.seat,g.day,g.gifts};
        g.dirty=!kept::write(gardenFile,&p,sizeof p);
        g.retry=150;
    }
}
#else
void remember(Garden&) {}
#endif
void gesture(int frame,bool giving) {
#ifndef WONDER_OFFLINE
    if (!w.walk) return;
    moves::Want m;
    m.move=giving?moves::HandOver:moves::TakeChest;
    m.phase=clip(frame/(giving?48.f:45.f));
    m.body[0]=w.her.x+kX*1024; m.body[1]=2560-w.her.y-392; m.body[2]=w.her.z+kZ*1024;
    m.yaw=angle(w.face);
    moves::want(m);
#else
    (void)frame; (void)giving;
#endif
}
void garden() {
    auto& g=w.yard;
    const Part& f=part("frame");
    if (flat(w.her-f.p)>49*M) { g.carrying=false; g.change=0; return; }
    remember(g);
    put("frame",f.p,f.yaw);
    P x=right(along(f.yaw)),z=along(f.yaw);
    const P home=site("passenger"),hand=w.her+up(.94f)+w.face*207;
    P seat[2];
    for (int i=0;i<2;++i) {
        const P base=f.p+x*((i?1:-1)*.59f*M);
        const P pivot=base+up(2.22f);
        Seat& s=g.swing[i];
        const bool brushed=w.walk && close(w.her,base,.47f,.9f);
        if (brushed && !s.brushed) {
            s.speed+=dot(w.face,z)>0?-.029f:.029f;
            sound("swing",base);
        }
        s.brushed=brushed;
        s.speed=(s.speed-sinf(s.a)*.00619f)*(i==g.seat?.9981f:.989f);
        s.a+=s.speed;
        if (fabsf(s.a)>.63f) { s.a=copysignf(.63f,s.a); s.speed*=-.55f; }
        put("swing",pivot,f.yaw,s.a);
        seat[i]=pivot-(up(cosf(s.a))+z*(sinf(s.a)*M))*1.712f;
        for (float side:{-1.f,1.f}) {
            const P leg=f.p+x*((i?1:-1)*1.35f*M)+z*(side*.61f*M);
            box(leg-z*83,leg+z*83,.056f,1.22f,4+i);
        }
    }
    const int target=dot(w.her+w.face*200-f.p,x)>0?1:0;
    if (g.carrying && (!w.walk || !close(w.her,f.p,4))) { g.carrying=false; g.change=0; }
    if (w.walk && w.action && !g.change) {
        if (!g.carrying && g.seat<0 && close(w.her,home,1.23f,1)) {
            g.from=home; g.carrying=true; g.change=36;
            sound("hit_stone",home,.35f);
        } else if (close(w.her,seat[target],1.55f,1.34f)) {
            if (g.seat!=target || g.carrying) {
                g.from=g.carrying?hand:g.seat<0?home:seat[g.seat];
                if (g.seat<0) g.day=w.day;
                g.seat=target; g.carrying=false; g.change=36; g.dirty=true; g.retry=0;
            }
            g.swing[target].speed=.034f;
            g.swing[1-target].speed=-.026f;
            sound("chain",seat[target]);
        }
    }
    if (g.seat>=0) {
        int days=(365+w.day-g.day)%365;
        int gifts=days>180?0:std::min(3,days);
        if (gifts>g.gifts) { g.gifts=gifts; g.dirty=true; g.retry=0; g.swing[g.seat].speed=.025f; }
    }
    P p=g.carrying?hand:g.seat<0?home:seat[g.seat];
    float tilt=g.seat<0?0:g.swing[g.seat].a;
    if (g.change) {
        gesture(36-g.change,!g.carrying);
        const float t=ease((36-g.change)/32.f);
        p=mix(g.from,p,t)+up(.68f*sinf(pi*t));
        tilt*=t;
        --g.change;
    }
    put("passenger",p,f.yaw,tilt);
    if (g.gifts>=1) put("hat",p,f.yaw,tilt);
    if (g.gifts>=2) put("scarf",p,f.yaw,tilt);
    if (g.gifts>=3) put("top",p,f.yaw,tilt);
}

P point(int row,int i) { return vec(w.table.point[w.table.row[row].first+i].p); }
float span(int row) { return len(point(row,1)-point(row,0))+len(point(row,2)-point(row,1)); }
P onBelt(int row,float distance,float& slope) {
    P a=point(row,0),b=point(row,1),c=point(row,2);
    const float bottom=len(b-a);
    if (distance<bottom) { slope=0; return mix(a,b,distance/bottom); }
    slope=-atan2f(c.y-b.y,flat(c-b));
    return mix(b,c,(distance-bottom)/len(c-b));
}
void coal(float wet) {
    auto& q=w.coal;
    if (q.back<0 || q.out<0) return;
    const P stop=site("blade"),jetty=point(q.out,0);
    if (flat(w.her-stop)>86*M) { q.racing=false; return; }
    const float yaw=angle(point(q.back,1)-stop);
    const P side=right(along(yaw));
    put("blade",stop,yaw);
    if (q.wiped>0) {
        --q.wiped;
        for (int i=-1;i<=1;i+=2) put("soot",stop+side*(86.f*i)+along(yaw)*45,yaw,0,0,q.won?1.35f:.8f);
        if (q.won) for (int i=0;i<4;++i)
            put("boot",jetty+side*(i%2?78.f:-78.f)-along(yaw)*(144.f+i*188)+up(.015f),yaw+pi);
    }
    if (!q.racing && q.wiped<630 && wet>.1f && (w.contact==q.back || w.contact==q.out)) {
        const P a=point(w.contact,0),b=point(w.contact,1);
        float d=len(b-a)+dot(w.her-b,unit(point(w.contact,2)-b));
        if (dot(w.her-b,b-a)<0) d=dot(w.her-a,unit(b-a));
        if (w.contact==q.out || d>16*M) {
            q.racing=true; q.returning=w.contact==q.back; q.won=false;
            q.distance=d; q.wiped=0;
            sound("hit_water",w.her);
        }
    }
    if (!q.racing) return;
    const int row=q.returning?q.back:q.out;
    q.distance+=w.table.row[row].v[0]*M/30;
    if (!q.returning && q.distance>=span(row)) {
        q.returning=true; q.distance=span(q.back);
        sound("chain",point(q.back,2));
    }
    if (q.returning && w.walk && close(w.her,jetty,3.7f,1.16f)) q.won=true;
    for (int i:{-1,1}) {
        float slope;
        const float d=q.distance+116*i;
        if (q.returning && d<.41f*M) continue;
        P p=onBelt(q.returning?q.back:q.out,d,slope);
        put("boot",p+side*(77.f*i)+up(.032f),yaw+(q.returning?pi:0),q.returning?-slope:slope,0,1.25f);
    }
    if (q.returning && q.distance<.41f*M-116) {
        q.racing=false; q.wiped=750;
        sound(q.won?"bell_cycle":"clank",stop);
    }
}

void cleaners() {
    if (w.wash<0 || flat(w.her-point(w.wash,0))>65*M) return;
    P deck; float yaw;
    if (!toys::deck(w.wash,deck,yaw)) return;
    const P ahead=along(yaw),side=right(ahead);
    const P man=deck+side*264+ahead*48;
    if (w.contact==w.wash) {
        if (!w.ridden) sound("chain",deck);
        w.ridden=150;
    } else if (w.ridden) --w.ridden;
    person(2,"cleaner.m",man,yaw,w.ridden>95?ActLetsThrough:w.ridden?ActWatch:ActWindows,w.ridden>0);
    put("pail",deck+side*306-ahead*162,yaw);
}
}
int board(float& x,float& y,float& z,int side) {
    if (w.boarded && (w.transfer+1!=w.age || len(P{x,y,z}-w.stepFrom)>3*M)) w.boarded=0;
    if (w.wash<0 || (!side && !w.boarded)) return 0;
    P deck; float yaw;
    if (!toys::deck(w.wash,deck,yaw)) return 0;
    const P here={x,y,z},axis=right(along(yaw));
    if (!w.boarded) {
        if (!close(here,deck,2.45f,.62f) || side*dot(deck-here,axis)<90) return false;
        w.stepFrom=here; w.across=side>0?-.53f:-.03f;
        w.boarded=1;
    }
    P next=mix(w.stepFrom,deck+axis*(M*w.across),ease(w.boarded/11.f));
    next.y+=M*.86f*sinf(pi*w.boarded/11);
    w.transfer=w.age;
    x=next.x; y=next.y; z=next.z;
#ifndef WONDER_OFFLINE
    moves::Want step;
    step.move=w.across<-.25f?moves::HurdleRight:moves::HurdleLeft;
    step.phase=w.boarded/11.f;
    step.body[0]=x+kX*1024; step.body[1]=2560-y-392; step.body[2]=z+kZ*1024;
    step.yaw=yaw;
    moves::want(step);
#endif
    if (++w.boarded>11) { w.boarded=0; return 2; }
    return 1;
}
namespace {

// A round of cheese. The ground, including the cambers and the kerbs,
// decides where it goes. A boot behind it buys another few yards.
void market() {
    auto& r=w.wheel;
    P a=site("cheese");
    if (flat(w.her-a)>95*M) { r={}; return; }
    if (r.age<0) {
        r.at=ground(a);
        if (w.walk && close(w.her,r.at,2.7f)) {
            r.age=0; r.velocity=unit(block(202.04f,306.98f)-a)*38;
            sound("hit_wood",a);
        }
    }
    if (r.age>=0) {
        ++r.age;
        if (r.rest) {
            ++r.rest;
            if (r.rest>1200 && !close(w.her,r.at,14)) { r={}; return; }
        } else {
            if (r.touches>0) --r.touches;
            if (!r.touches && close(w.her,r.at,.79f,.9f)) {
                r.velocity=w.face*59; r.touches=18; sound("hit_wood",r.at);
            }
            const P p=r.at;
            const P q=ground(p+r.velocity);
            cityphys::Walk foot;
            foot.from[0]=p.x; foot.from[1]=p.y; foot.from[2]=p.z;
            foot.to[0]=q.x; foot.to[1]=q.y; foot.to[2]=q.z;
            foot.height=219; foot.climb=47; foot.radius=92; foot.who=-1;
            const auto hit=cityphys::slide(foot);
            const P d=vec(hit.normal);
            if (hit.kind!=cityphys::NOTHING) {
                r.velocity=r.velocity-d*(1.61f*dot(d,r.velocity));
                if (r.age%4==0) sound("hit_wood",p,.35f);
            }
            r.at=ground(vec(hit.pos));
            r.spin+=flat(r.at-p)/113;
            float speed=fminf(61,flat(r.velocity)*.998f+(p.y-r.at.y)*.062f);
            r.velocity=unit(r.velocity)*speed;
            if (r.age>570 || hit.stuck || speed<6 || fabsf(q.y-p.y)>110) {
                r.rest=1; r.at=p; sound("hit_stone",p);
            }
        }
    }
    const float tilt=ease(r.rest/18.f);
    put("cheese",r.at+up(.266f-.166f*tilt),angle(r.velocity),remainderf(r.spin,2*pi)*(1-tilt),pi*.5f*(1-tilt));
    if (r.rest) for (int i=0;i<3;++i) {
        const P p=ground(r.at+along(i*2.2f)*166);
        put("crumb",p,0,0,0,.42f);
    }
}
// The bird leaves you the smallest chip. Follow it along the rope to
// the other bollard and it brings the whole one back.
void quay() {
    auto& b=w.bird;
    const P a=site("gull"),end=block(465.142f,189.707f,.84f);
    if (flat(w.her-a)>63*M) { b={}; return; }
    if (b.age<0 && w.walk && close(w.her,a,2.9f)) { b.age=0; sound("wings",a); }
    float t=b.age/30.f;
    if (b.age>=0) ++b.age;
    if (t>2 && t<11 && w.walk && close(w.her,end,3.1f)) b.followed=true;
    const float f=clip(t/5)-clip((t-11)/5);
    const bool fly=f>0 && f<1;
    const float yaw=t<11?0:pi;
    P p=mix(a,end,f)+up(.18f+3.15f*sinf(pi*f));
    p.x-=sinf(f*pi)*(t<11?1040:1670);
    b.at=p;
    put("gull",p,yaw+pi,fly?-.17f:0);
    for (int i:{-1,1}) {
        const float flap=fly?.58f*sinf(t*18):-.28f;
        put("wing",p+right(along(yaw))*(i*37.f)+up(.04f),yaw+(i<0?pi:0)+(fly?0:1.25f*i),0,flap,fly?1:.53f);
    }
    const bool carried=t<10 || (b.followed && t<15.8f);
    put("chip",carried?p+up(.058f)+along(yaw)*129:(b.followed?a:end)+up(.017f),.93f);
    if (t>0) put("chip",a+up(.018f)+P{36,0,0},0,0,0,.52f);
    if (t>48 && !close(w.her,a,9)) b={};
}
void regatta() {
    auto& r=w.fleet;
    const P c=site("boat0");
    if (flat(w.her-c)>52*M) { r={}; return; }
    const float size=part("boat0").yaw;
    const float radius=1610*size;
    const P pool=c+P{0,331*size,0};
    if (r.age<0 && w.walk && close(w.her,pool,2340*size/M,1.62f)) {
        r.age=0; sound("hit_water",w.her);
    }
    const float t=fmaxf(0,r.age/30.f);
    if (r.age>=0) ++r.age;
    const char* sails[]={"boat0","boat1","boat2"};
    for (int i=0;i<3;++i) {
        const float start=pi+(i-1)*.36f;
        const float drift=clip(t/24);
        const float reach=radius+(i-1)*192*size;
        float yaw=start+2*pi*drift*(1+.044f*i);
        if (r.lead==i) yaw+=r.phase;
        P p=pool+along(yaw)*reach;
        if (r.age>0 && t<20 && r.lead<0 && close(w.her,p,1.1f,1.3f)) {
            r.lead=i; sound("hit_water",p);
        }
        put(sails[i],p+up(.015f*sinf(t*5+i)),yaw-pi*.5f,0,.16f*sinf(t*3+i));
    }
    if (r.lead>=0 && t<24) r.phase=fminf(1.27f,r.phase+.009f);
    if (t>57 && !close(w.her,pool,11)) r={};
}
// A burst string at the parcels office. One postcard can travel on her
// coat and drop back onto the opposite platform.
void parcels() {
    if (w.mailBelt<0) return;
    const int row=w.mailBelt;
    const P start=point(row,0),end=point(row,6);
    if (flat(w.her-start)>74*M) { w.cards=w.kept=-1; return; }
    if (w.cards<0 && w.walk && close(w.her,start,2.8f)) { w.dropped=w.cards=0; sound("hit_cloth",start); }
    if (w.cards<0) return;
    const float t=w.cards++/30.f;
    for (int i=0;i<7;++i) {
        float d=fmaxf(0,(t-.43f*i)*3.41f*M);
        int j=1;
        while (j<6 && d>len(point(row,j)-point(row,j-1))) {
            d-=len(point(row,j)-point(row,j-1)); ++j;
        }
        const P a=point(row,j-1),b=point(row,j);
        const float f=d/len(b-a);
        const float rise=ease(t*2)*(1-(j==6?ease(f):0));
        const float yaw=angle(b-a);
        P p=mix(a,b,f)+right(along(yaw))*(sinf(i*13.f+t*3)*134*rise+(1-rise)*(i-3)*61);
        p=p+up(.064f+i*.003f+rise*(.91f+.52f*sinf(t*5+i)));
        if (w.kept<0 && t>1 && t<14 && close(w.her+up(1.05f),p,.65f,.49f)) {
            w.kept=i; sound("hit_cloth",p);
        }
        if (w.kept==i) {
            if (!w.dropped) {
                w.coat=w.her+up(1.21f)-w.face*117;
                if (close(w.her,end,1.35f,1.5f) || t>17) {
                    w.dropped=w.cards;
                    const auto below=cityphys::under(w.her.x,w.her.y,w.her.z,34,16);
                    w.landing=close(w.her,end,1.35f,1.5f)?end+up(.081f):P{w.her.x,below.y+4,w.her.z};
                }
            }
            float u=w.dropped?ease((w.cards-w.dropped)/44.f):0;
            p=mix(w.coat,w.landing,u)+right(w.face)*(97*sinf(2*pi*u));
            put("card",p,angle(w.face),-1.54f*(1-u),.21f*sinf(4*pi*u),1.15f);
        } else put("card",p,yaw+.17f*(i-3),rise*(.68f*sinf(t*5+i)-.92f),rise*.74f);
    }
    if (t>58 && !close(w.her,end,12)) w.cards=w.kept=-1;
}

bool path(P start,P end) {
    for (int i=0;i<=22;++i) {
        P p=ground(mix(start,end,i/22.f));
        int x=int(p.x/256),z=int(p.z/256);
        if (unsigned(x)>=w.width || unsigned(z)>=w.width || !w.surface) return false;
        unsigned kind=w.surface[x*w.width+z];
        if ((kind&8) || (kind&7)==cityphys::WATER || fabsf(p.y-start.y)>140 ||
            !cityphys::space(p.x,p.y+14,p.z,345,144)) return false;
    }
    return true;
}
void fetch(float hour) {
    auto& d=w.dog;
    if (d.age<0) {
        if (!w.walk || w.age%1800!=240 || hour<7 || hour>20 ||
            fabsf(ground(w.her).y-w.her.y)>24 || w.contact>=0) return;
        P from=w.her+right(w.face)*215;
        P end=ground(from+w.face*(9*M));
        if (!path(from,end)) return;
        d.start=ground(from); d.end=end; d.age=0;
    }
    if (!close(w.her,d.start,37,5)) { d={}; return; }
    if (d.thrown && d.age>739) {
        put("ball",d.ball,0,0,0,.78f);
        if (++d.age>1450 && !close(w.her,d.ball,5)) d={};
        return;
    }
    int t=d.age++;
    if (t>=101 && !close(w.her,d.start,.87f)) d.ready=true;
    if (t>=104 && t<330 && !d.thrown && w.walk && d.ready && close(w.her,d.start,.87f)) {
        d.thrown=true; d.age=t=330; sound("hit_rubber",d.start);
    }
    const float run=d.thrown?clip((t-345)/72.f):0;
    const float back=d.thrown?clip((t-445)/107.f):0;
    float f=t<104?1-clip(t/104.f):d.thrown?run-back:clip((t-336)/133.f);
    if (t>635) f=clip((t-635)/104.f);
    const bool leaving=t>635 || (t>=330 && !d.thrown);
    const float turn=(!leaving && t<330)?1:t<350?1-ease((t-330)/15.f):
                     d.thrown?ease((t-416)/23.f)*(1-ease((t-615)/20.f)):0;
    const float yaw=angle(d.end-d.start)+pi*turn;
    d.dog=ground(mix(d.start,d.end,.064f+.936f*f));
    const bool racing=f>0 && f<1;
    person(3,"dog",d.dog,yaw,racing?ActRun:ActStand);
    const P muzzle=d.dog+along(yaw)*171+up(.525f);
    if (t<100 || (t>=419 && t<553) || (!d.thrown && t>330)) d.ball=muzzle;
    else {
        const float s=d.thrown?clip((t-330)/62.f):0;
        d.ball=ground(mix(d.start,d.end,t>=553?0:s))+up(.062f+.78f*fabsf(sinf(s*3*pi))*(1-s));
        if (t<113 || (t>=553 && t<566)) d.ball=mix(muzzle,d.ball,ease((t<113?t-100:t-553)/13.f));
    }
    put("ball",d.ball,0,t*.12f,0,.78f);
    if (t>=(d.thrown?739:469)) {
        w.cast[3].body.now.signs=uint8_t(127<<1);
        if (!d.thrown) d={};
    } else if (t<15 || t>(d.thrown?724:454)) {
        int left=t<15?15-t:t-(d.thrown?724:454);
        w.cast[3].body.now.signs=uint8_t((left*8)<<1);
    }
}
} // namespace
void open(toys::Sections get,const toys::Table& table) {
    w={}; w.table=table;
    { std::lock_guard<std::mutex> guard(lock); shown.n=0; }
    if (!get || !table.count) return;
    size_t n=0;
    const auto* parts=static_cast<const Part*>(get("WNDR",n));
    if (!parts || n%sizeof(Part) || n<31*sizeof(Part)) return;
    for (size_t i=0;i<n/sizeof(Part);++i) if (parts[i].name[15]) return;
    w.parts=parts; w.count=n/sizeof(Part);
    const auto* surf=static_cast<const uint8_t*>(get("SURF",n));
    w.width=unsigned(sqrt(double(n)));
    if (size_t(w.width)*w.width==n) w.surface=surf;
    for (int i=0;i<int(table.count);++i) {
        const auto& t=table.row[i];
        if (t.kind==toys::BELT && t.count==3) {
            if (!strcmp(t.name,"weir_coal")) w.coal.out=i;
            if (!strcmp(t.name,"weir_return")) w.coal.back=i;
        }
        if (t.kind==toys::LIFT && !strcmp(t.name,"fill_wash")) w.wash=i;
        if (t.kind==toys::BELT && t.count==7 && !strcmp(t.name,"st_nightmail")) w.mailBelt=i;
    }
}
void contact(const toys::Tick& t) {
    if (!w.parts || !t.free) return;
    w.contact=t.row;
    if (!close(t.p,site("frame"),2.8f) || t.air) return;
#ifndef WONDER_OFFLINE
    constexpr int seat=0x791003;
    const P d=site("frame")-t.p;
    if (flat(d)>1.75f*M && !close(t.p,site("passenger"),1.23f)) return;
    actkey::claim(actkey::Machine,seat,actkey::off_by(angle(t.face),d.x,d.z),flat(d)/M);
    if (actkey::holder().who!=actkey::Nobody && !actkey::mine(actkey::Machine,seat)) return;
#endif
    w.action=t.action;
}
void step(P feet,float yaw,bool walking,float hour,int day,float wet,std::vector<traffic::Obstacle>& seen,const traffic::Traffic* cars) {
    if (!w.parts) return;
    ++w.age;
    w.her=feet; w.face=along(yaw); w.walk=walking; w.day=day;
    w.solids=0; stage.n=0;
    collection(hour,seen,cars);
    sweep();
    garden();
    coal(wet);
    cleaners();
    market();
    quay();
    regatta();
    parcels();
    fetch(hour);
    for (auto& a:w.cast) { a.live=a.show; a.show=false; }
    w.action=false; w.contact=-1;
    std::lock_guard<std::mutex> guard(lock);
    shown.n=stage.n;
    std::copy_n(stage.parts,stage.n,shown.parts);
}
void join(std::vector<city::Person>& out) {
    for (const auto& a:w.cast) if (a.live && out.size()<kPeople) out.push_back(a.body);
}
void draw(std::vector<city::Moving>& out) {
    std::lock_guard<std::mutex> guard(lock);
    out.insert(out.end(),shown.parts,shown.parts+shown.n);
}
void nearby(float x0,float z0,float x1,float z1,float low,float high,void* ctx,toys::Visit fn) {
    for (int i=0;i<w.solids;++i) {
        const auto& o=w.solid[i];
        if (o.low>high || o.high<low || o.x[0]<x0-2300 || o.x[0]>x1+2300 || o.z[0]<z0-2300 || o.z[0]>z1+2300) continue;
        fn(ctx,o);
    }
}
} }
