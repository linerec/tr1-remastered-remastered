// JOY night. One night's work, including the small things left behind.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "nights.h"
#include "keep.h" // JOY keep
#include "city_people.h"
#include "city_folk_joy.h"
#include "city_traffic.h"
#include "city_physics.h"
#include "city_walls.h"
#include "city_gunplay.h"
#include "lara_moves.h"
#include <algorithm>
#include <mutex>
#ifndef NIGHT_OFFLINE
#include "city_sound.h"
#include "feelsound.h"
#include "city_hum.h"
#include "keep_hands.h" // JOY keep
#include "kept_file.h"
#include "city_twos.h"
#undef near // JOY keep. Kept files include the Windows memory model macros.
#endif

namespace trmod { namespace nights {
namespace {
using namespace city;
using toys::P;
enum Motion : uint8_t { Plain=0,Torch=FolkTorch,Tray=FolkTray,Hose=FolkHose,Cast=FolkCast,
                        Repair=FolkLampWork,Toss=FolkToss,Haul=FolkLowerRope };
constexpr float M=434, pi=3.14159265f;
P operator+(P a,P b) { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
P operator-(P a,P b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
P operator*(P a,float b) { return {a.x*b,a.y*b,a.z*b}; }
P m(float x,float y,float z) { return {M*x,M*y,M*z}; }
P up(float y) { return m(0,y,0); }
P face(float a) { return {sinf(a),0,cosf(a)}; }
P right(P d) { return {d.z,0,-d.x}; }
P vec(const float* p) { return {p[0],p[1],p[2]}; }
float yaw(P p) { return atan2f(p.x,p.z); }
float len(P p) { return sqrtf(p.x*p.x+p.y*p.y+p.z*p.z); }
float flat(P p) { return hypotf(p.x,p.z); }
float dot(P p,P q) { return p.x*q.x+p.z*q.z; }
float clip01(float t) { return fminf(1,fmaxf(0,t)); }
float ease(float t) { t=clip01(t); return t*t*(3-2*t); }
P mix(P a,P b,float t) { return a+(b-a)*clip01(t); }
P ground(P p) { p.y=cityphys::ground(p.x,p.y+160,p.z); return p; }
bool close(P a,P b,float radius,float high=2) { return fabsf(a.y-b.y)<high*M && flat(a-b)<radius*M; }
struct Part { char name[16]; unsigned mesh,tint; P p; float yaw; };
static_assert(sizeof(Part)==40,"fit_j_night");
struct Actor { Person body{}; bool live=false,show=false; };
struct Frame {
#ifndef NIGHT_OFFLINE
    TwoShown bicycle{};
    unsigned tint=0;
    int kind=-1;
#endif
    Moving things[96];
    GuestLamp bulbs[2];
    struct Power { unsigned row; float power; unsigned post; } switches[12];
    fight::Fleck mist[18];
    int n=0,lights=0,count=0,jets=0;
    const wchar_t *en=nullptr,*ko=nullptr;
} stage,shown,last;
std::mutex lock;
struct Shift {
    int night=-1,age=0,talk=0;
    const wchar_t *en=nullptr,*ko=nullptr;
    P her,dir,last;
    bool walk=false,still=false;
    int foot=-1;
    struct Tea {
        int t=-1,wait=0,drink=0;
        bool aboard=false,followed=false;
        P man;
    } tea;
    struct Bake { int t=-1,toss=-1; P aim,loaf; bool got=false; } bake;
    struct Milk {
        float distance=0,speed=0;
        int pause=0,stop=0,ridden=0;
        bool live=false,off=false,noticed=false,read=false;
        P step,drop,tail;
    } milk;
    struct Wash { int t=-1,kick=-1; bool raced=false,won=false; } wash;
    struct Cut { int t=-1,after=0; bool back=false,sorry=false; } cut;
    struct Roof { int t=-1; bool saved=false; } roof;
    struct Quay { int t=-1; bool helped=false; } quay;
    struct Lost { int t=-1,ride=-1; P from,end,at; bool taken=false,tied=false; } lost;
    Actor cast[10];
    cityphys::walls::Outline wall[10]{};
    int walls=0;
} w;
struct Town {
    const Part* parts=nullptr;
    size_t n=0;
    const unsigned char* surf=nullptr;
    unsigned width=0; // JOY grid
    toys::Table table;
    int lift=-1,brake=-1,step=-1,roof=-1,wash=-1,wind=-1;
} cityData;
const Part& part(const char* name) {
    for (size_t i=0;i<cityData.n;++i) if (!strcmp(name,cityData.parts[i].name)) return cityData.parts[i];
    static const Part empty{};
    return empty;
}
P site(const char* name) { return part(name).p; }
P point(int id,int j=0) { return vec(cityData.table.point[cityData.table.row[id].first+j].p); }
bool near(P p,float distance,float height=2) { return w.walk && close(w.her,p,distance,height); }
void put(const char* name,P p,float a=0,float pitch=0,float roll=0,float scale=1) {
    if (stage.n>=96 || scale<=0) return;
    const Part& v=part(name);
    const float s=sinf(a*.5f),c=cosf(a*.5f),d=sinf(pitch*.5f),e=cosf(pitch*.5f),f=sinf(roll*.5f),g=cosf(roll*.5f);
    stage.things[stage.n++]={{p.x,p.y,p.z},{c*d*g+s*e*f,s*e*g-c*d*f,c*e*f-s*d*g,c*e*g+s*d*f},
                             v.mesh,v.tint,0x6e6974,0,scale};
}
void glow(P p,float reach,float power) {
    if (stage.lights<2) stage.bulbs[stage.lights++]={{p.x+kX*1024,2560-p.y,p.z+kZ*1024},reach*M,
                                                      {1,.76f,.45f},power,false,{}};
}
void power(const char* name,float amount) {
    const auto& v=part(name);
    if (stage.count<12) stage.switches[stage.count++]={v.tint,v.yaw*amount,~0u};
}
void sound(const char* key,P at,float strength=.55f) {
#ifndef NIGHT_OFFLINE
    float p[]={at.x,at.y,at.z};
    if (!feelsound::reply(key,strength,p)) citysound::play(key,p,strength);
#else
    (void)key; (void)at; (void)strength;
#endif
}
void say(const wchar_t* en,const wchar_t* ko) { w.en=en; w.ko=ko; w.talk=114; }
void solid(P a,P b,float half,float height) {
    if (w.walls>=10) return;
    auto& o=w.wall[w.walls++];
    o={};
    P side=right(b-a)*(half*M/fmaxf(1,flat(b-a)));
    for (P p:{a+side,b+side,b-side,a-side}) {
        o.x[o.n]=p.x; o.z[o.n]=p.z; o.cover[o.n++]=-1e9f;
    }
    o.low=a.y; o.high=a.y+height*M; o.kind=cityphys::BUILDING;
    o.index=-620000-w.walls; o.matter=cityphys::STEEL;
    cityphys::walls::normals(o);
}
void actor(int id,const char* dress,P p,float a,Act act,Motion job=Plain,bool glad=false) {
    Actor& who=w.cast[id];
    Person& b=who.body;
    PersonState s{};
    s.p[0]=p.x; s.p[1]=p.y; s.p[2]=p.z; s.yaw=a; s.act=act;
    s.beach=job;
    if (glad) { s.mien=MienJoy; s.felt=216; }
    if (!who.live) {
#ifndef NIGHT_OFFLINE
        b.look=uint16_t(people_look(dress,181+id*127));
        b.wears=people_wears(b.look,847+id);
#else
        (void)dress;
#endif
        b.now=s;
    }
    if (!who.live || b.now.act!=act || b.now.beach!=s.beach) {
        b.before=b.now.act; b.before_manner=b.now.manner;
    } else s.since=b.now.since+1.f/30;
    float distance=flat(p-vec(b.now.p));
    s.walked=b.now.walked+(act==ActWalk?distance/M:0);
    b.was=distance>155?s:b.now; b.now=s; who.show=true;
}
void gesture(moves::Move which,float phase) {
#ifndef NIGHT_OFFLINE
    if (!w.walk || w.foot>=0) return;
    moves::Want q;
    q.body[0]=w.her.x+kX*1024; q.body[1]=2560-w.her.y-392; q.body[2]=w.her.z+kZ*1024;
    q.yaw=yaw(w.dir); q.move=which; q.phase=clip01(phase);
    moves::want(q);
#else
    (void)which; (void)phase;
#endif
}
// Soft curls out of a cup or up through a grate, the same sprites as a shot's dust.
void steam(P p,float size=1) {
    for (int i=0;i<3;++i) {
        const float f=((w.age+17*i)%51)/51.f;
        if (stage.jets>=18 || len(p-w.her)>40*M) return;
        const P q=p+m(.091f*f*f+.012f*sinf(7*f+i),.03f+.26f*f,.022f*sinf(9*f))*size;
        stage.mist[stage.jets++]={{q.x,q.y,q.z},0,{0,1,0},(.034f+.075f*f)*size*M,{.86f,.87f,.9f},
                                  .3f*sinf(pi*f),f*1.7f,1.7f,float(i),0};
    }
}
P pier(float x,float y,float z) {
    const Part& h=part("hut");
    P d=face(h.yaw);
    return h.p+d*(x*M)+up(y)+right(d)*(z*M);
}
// Follow the height of the actual sleepers, including the dip before the chain.
P plank(float x) {
    const int id=cityData.brake;
    const P d=face(part("hut").yaw),a=pier(x,0,-10.22f);
    P p=point(id,int(cityData.table.row[id].count)-1);
    for (int i=int(cityData.table.row[id].count)-2;i>=0;--i) {
        P q=point(id,i);
        if (dot(q-a,d)<=0) {
            const float boards=mix(p,q,dot(a-p,d)/dot(q-p,d)).y-.39f*M;
            const float apron=site("apron").y-.67f*M*fmaxf(0,11.8f-x);
            return {a.x,fmaxf(boards,apron),a.z};
        }
        p=q;
    }
    return a;
}
#include "keep_round.inl" // JOY keep
void tea(bool night) {
    auto& r=w.tea;
    const P counter=site("china"),station=pier(-21.88f,9.65f,-8.56f);
    if (flat(w.her-counter)>142*M) return;
    put("boards",site("boards"));
    const char* cup[]={"china","ruby","jade"};
    if (!night || flat(w.her-counter)>75*M) { for (auto key:cup) put(key,site(key)); return; }
    P deck; float a;
    if (!toys::deck(cityData.lift,deck,a)) return;
    const P start=point(cityData.lift),top=point(cityData.lift,1);
    const float along=part("hut").yaw;
    P d=face(along),z=right(d);
    if (!r.aboard && near(start,30,20) && deck.y<start.y+36) r.aboard=true;
    if (r.aboard && r.t<0 && deck.y>top.y-5) r.t=0;
    int t=r.t;
    if (t>=0 && t<1300) ++r.t;
    const P gate=plank(-17.96f),crew=site("apron");
    P man=deck+d*282;
    float turn=along+pi*.5f;
    if (t>=0) {
        if (t<84) {
            man=mix(top+d*282,gate,t/84.f);
            man.y=mix(top,gate,(t-16)/29.f).y;
        }
        else if (t<178) {
            man=mix(gate,pier(-21.47f,9.65f,-9.28f),(t-84)/94.f);
            man.y=mix(gate,station,(t-84)/26.f).y;
            turn=along+2.88f;
        } else if (t<285) {
            man=mix(pier(-21.47f,9.65f,-9.28f),station,(t-178)/23.f);
            turn=along+pi*(1+ease((t-265)/20.f))-.39f*ease((t-265)/20.f);
        } else if (t<382) {
            man=mix(station,gate,(t-285)/97.f); turn=along-.39f;
            man.y=mix(station,gate,(t-356)/26.f).y;
        } else {
            man=plank(-17.96f+29.99f*clip01((t-382)/739.f)); turn=along;
            if (t>1121) man=mix(man,crew,(t-1121)/15.f);
        }
    }
    r.man=man;
    const bool carry=t>=229 && t<1182,walk=(t>=0 && t<201) || (t>=285 && t<1136);
    if (r.aboard) {
        actor(0,"warden",man,turn,walk?ActWalk:t<0?ActWatch:t>=1190?ActNod:ActServe,
              carry?Tray:walk?Torch:Plain,r.followed);
        if (t>=396 && t<1090 && near(man,4.6f,1.7f) && dot(w.her-man,d)<0) r.followed=true;
        if (t==204 || t==1150) sound("bottles",man,.37f);
        if (t==246 && near(man,6)) say(L"Mind the screws. They catch the light.",L"\ub098\uc0ac \uc870\uc2ec\ud574\uc694. \ube5b\uc5d0 \ubc18\uc9dd\uc774\uc8e0.");
        const P dir=face(turn);
        // The torch clips to his jacket while both hands carry the tray.
        bool clipped=carry || !walk;
        P torch=man+up(clipped?.967f:1.13f)+dir*(clipped?42.f:157.f)+right(dir)*(clipped?74.f:86.f);
        bool dark=t>=1091 && t<1157;
        if (!dark) {
            put("torch",torch,turn,.61f);
            P spot=carry && t>390?plank(fminf(12,-17.96f+29.99f*(t-382)/739.f+1.18f)):man+dir*425;
            spot=spot+right(dir)*(sinf(w.age*.093f)*104);
            const P light=t>=1157?crew+d*263+up(1.41f):spot+up(.48f);
            // The next square already has all the pier bulbs it can take.
            const float reach=light.z+2.55f*M<96*1024-24?2.55f:fminf(2.55f,(328*1024-24-light.x)/M);
            if (reach>.28f) glow(light,reach,t>=1157?.54f:1.13f);
        }
    }
    P tray=man+face(turn)*147+up(1.21f);
    float tilt=0;
#ifndef NIGHT_OFFLINE
    P left,rightPalm;
    if (carry && keep::palms(w.cast[0].body,w.age/30.,left,rightPalm)) {
        tray=mix(left,rightPalm,.5f)+up(.041f);
        tilt=std::clamp(atan2f(rightPalm.y-left.y,fmaxf(120,flat(rightPalm-left))),-.15f,.15f);
    }
#endif
    // JOY keep. Set down the tray, leave the spare in its place as the tray lifts.
    float lift=ease((t-238)/19.f);
    tray=mix(site("ruby")+up(.033f),tray,lift);
    tilt*=lift;
    if (carry || (t>=201 && t<229)) {
        put("tray",tray,turn,0,tilt);
        for(int j=-1;j<=1;++j)
            put("ring",tray+(right(face(turn))*cosf(tilt)+P{0,sinf(tilt),0})*(j*81.f)+up(.003f),turn,0,tilt);
    }
    for (int i=0;i<2;++i) {
        const P p=crew+d*(i?665.f:402.f)+z*(i?166.f:-135.f);
        const int give=1146+i*20;
        actor(1+i,i?"builder":"docker",p,along+pi,t>=give+15?ActWarmCup:t>=1100?ActServe:ActWait,Plain,t>=give);
        P home=site(cup[i]);
        if (t>=239) put("ring",home);
        if (t<give+15) {
            float f=ease((t-198)/8.f);
            P across=right(face(turn))*cosf(tilt)+P{0,sinf(tilt),0};
            P pos=mix(home,tray+across*(i?-81.f*lift:81.f),f);
            P reach=p-d*145+up(1.19f);
#ifndef NIGHT_OFFLINE
            if(t>=give && keep::palms(w.cast[1+i].body,w.age/30.,left,rightPalm))
                reach=rightPalm+z*32-up(.061f);
#endif
            float pass=ease((t-give)/15.f);
            pos=mix(pos,reach,pass);
            float handle=turn+(i?pi:0);
            put(cup[i],pos,handle+pass*remainderf(along+pi-handle,2*pi),0,i?-tilt:tilt);
            steam(pos+up(.118f));
        } else if (t<1280) steam(p-d*145+up(1.28f));
    }
    const P spare=site("jade");
    if (!r.drink && t>=260 && near(spare,1.87f,1.4f) && w.still) {
        if (++r.wait>=45) { r.drink=1; keep::mark(keep::Tea); sound("bottles",spare,.29f); }
    } else r.wait=0;
    if (r.drink>0 && r.drink<110) {
        if (!near(spare,2.1f)) r.drink=110;
        else { gesture(moves::TakeChest,r.drink/46.f); ++r.drink; }
    }
    float f=ease(r.drink/32.f)-ease((r.drink-78)/32.f);
    P p=mix(spare+(up(.033f)-z*10)*(ease((t-198)/8.f)-lift),w.her+w.dir*165+right(w.dir)*51+up(1.24f),f);
    put("jade",p,along+f*remainderf(yaw(w.dir)-along,2*pi),0,.09f*f);
    if (r.drink<110) steam(p+up(.117f)); else put("ring",spare+d*68);
}

void bakery(float hour) {
    auto& r=w.bake;
    const P oven=site("fire"),grate=site("draught"),van=site("breadvan");
    const bool baking=hour>=3.65f && hour<6.25f;
    power("oven",baking?1.f:0.f);
    if (flat(w.her-oven)>125*M) return;
    put("hatch",oven); put("grate",grate);
    if (!baking && !w.roof.saved) return;
    put("breadvan",van,part("breadvan").yaw);
    put("rack",site("rack"));
    solid(van-m(2,0,0),van+m(2,0,0),.84f,1.79f);
    if (!baking) return;
    put("fire",oven);
    for (int i=-1;i<=1;++i) steam(grate+m(.4f*i,.05f,0),3.7f);
    const P baker=ground(oven+m(-1.34f,0,-.98f));
    if (r.t<0 && near(baker,9)) { r.t=0; sound("shutter",baker); }
    int t=r.t;
    if (t>=0 && t<9999) ++r.t;
    // The first tin loses its end loaf. She gets a fresh one.
    for (int j=0;j<3;++j) {
        float f=clip01((t-j*56)/108.f);
        if (t<j*56 || t>=j*56+108) continue;
        P pos=oven+m(-.76f-f*2.85f,1.094f-f*.172f,0);
        put("tin",pos,0,0,.057f);
        for (int k=0;k<4;++k) if (j || k || t<59)
            put("loaf",pos+m(k&1?.177f:-.177f,.033f,k&2?-.12f:.12f),0,0,.057f);
    }
    P fall=oven+m(-2.5f,1.04f,.12f);
    if (t>=0 || keep::has(keep::Gull)) {
        float f=clip01((t-59)/26.f);
        P end=ground(oven+m(-2.62f,0,-1.63f)); // JOY keep. Out on her side of the rollers.
        r.loaf=mix(fall,end,clip01((t-59)/35.f))+up(.54f*sinf(pi*f)+.19f*sinf(pi*clip01((t-85)/10.f)));
        // JOY keep. A quick walk in, a peck and a much slower walk away.
        if (t>=59 && t<209 && !keep::has(keep::Gull)) {
            float peck=ease((t-104)/9.f)-ease((t-113)/10.f);
            float away=clip01((t-115)/94.f);
            P bird=ground(end+m(-.36f-2.72f*(1-clip01((t-59)/48.f))-1.49f*away,0,-3.12f*away));
            float a=pi*(.5f+.64f*ease((t-113)/13.f));
            float bob=.026f*fabsf(sinf(.42f*t))*(1-peck);
            put("gull",bird+up(bob),a,peck*.62f,.05f*sinf(.42f*t),1.16f);
            P beak=bird+face(a)*159+up(.21f+bob-.192f*peck);
            put("loaf",mix(r.loaf,beak,ease((t-108)/6.f)),.42f+away,0,.43f*(1-f));
        }
        if(t==209) keep::mark(keep::Gull);
        if(keep::has(keep::Gull)) {
            P nest=ground(end-m(1.85f,0,3.12f));
            put("gull",nest,pi,.55f*ease(sinf(t*.1f)),0,1.16f);
            put("loaf",nest-m(0,0,.32f),1.42f,0,0,.62f);
        }
        if (t==85) sound("hit_wood",end,.35f);
        if (t>90 && r.toss<0 && near(baker,5,1) && flat(w.her-baker)>1.25f*M &&
            w.her.z<baker.z+200 && dot(w.dir,baker-w.her)>0) {
            r.toss=0; r.aim=w.her+w.dir*156+up(1.68f);
            say(L"That one's for the gulls. Here.",L"\uadf8\uac74 \uac08\ub9e4\uae30 \uc904 \uac70\uc608\uc694. \uc790, \uc5ec\uae30\uc694.");
        }
    }
    int s=r.toss;
    actor(3,"cook.m",baker,s>=0?yaw(r.aim-baker):t>59?yaw(w.her-baker):0,
          s>=0 && s<38?ActServe:s>=58?ActNod:t>59 && t<164?ActWave:ActCounter,s>=0 && s<38?Toss:Plain,r.got);
    if (s<0) return;
    if (s<100) ++r.toss;
    P hand=baker+face(yaw(r.aim-baker))*167+up(1.11f);
    float f=clip01((s-15)/34.f);
    P p=mix(hand,r.aim,f)+up(1.12f*sinf(pi*f));
    if (s>=26 && s<=73 && near(r.aim-up(1.68f),1,.57f)) gesture(moves::CatchHigh,(s-26)/47.f);
    if (s==49) {
        r.got=near(p-up(1.68f),1,.57f);
        if (r.got) sound("hit_cloth",p);
    }
    if (s>49) p=r.got?w.her+w.dir*156+up(1.68f-.64f*ease((s-49)/22.f)):
        mix(r.aim,ground(r.aim),ease((s-49)/19.f));
    if (!r.got || s<78) put("loaf",p,1.4f*f,0,.46f*sinf(pi*f),r.got?1-ease((s-67)/11.f):1);
}

void cat(P p,float a,float speed) {
    put("cat",p,a);
    for (int i:{-1,1}) for (int j:{-1,1}) {
        float swing=i*j*.62f*speed*sinf(w.age*.47f);
        put("paw",p+up(.184f)+face(a)*(49.f*j)+right(face(a))*(21.f*i),a,swing);
    }
}
void milk(float hour,std::vector<traffic::Obstacle>& seen) {
    auto& r=w.milk;
    P a=site("float");
    if (flat(w.her-a)>99*M) return;
    if (hour<4 || hour>=7) { r.live=false; return; }
    if (!r.live && !near(a,21,4)) return;
    if (!r.live) {
        r.live=true; r.pause=178;
        r.step=point(cityData.step);
    }
    P p=r.step+m(2.91f,-.236f,0);
    put("float",p,part("float").yaw);
    put("board",r.step);
    for (int i=0;i<5;++i) put("pint",r.step+m(.42f,.63f,(i-2)*.181f));
    solid(p-m(2.36f,0,0),p+m(2.32f,0,0),.84f,2.145f);
    actor(4,"porter.m",p+m(1.72f,.78f,-.34f),pi*.5f,ActSit);
    seen.push_back({p.x,p.z,pi*.5f,r.speed*30,0,375,1040,1500,0,0x75400001u});
    const float route=flat(point(cityData.step,1)-point(cityData.step));
    const float fraction[]={.255f,.55f,.808f,1.f};
    if (keep::has(keep::Saucer)) {
        r.drop=ground(a+P{route*fraction[keep::book.door],0,830});
        if(!r.off) { r.off=true; r.tail=r.drop-m(.31f,0,0); }
        put("saucer",r.drop);
    }
    for (int i=0;i<r.stop;++i) {
        P door=ground(a+P{route*fraction[i],0,690});
        put("pint",door);
        if (i&1) put("pint",door+m(.16f,0,0));
    }
    if (w.foot==cityData.step) ++r.ridden;
    if (r.ridden>=15 && !r.off && w.foot!=cityData.step && near(r.step,6,.53f) &&
        fabsf(w.her.y-ground(w.her).y)<52 && fabsf(w.her.z-p.z)>M) {
        int nearest=0;
        for(int i=1;i<4;++i)
            if(fabsf(r.distance-route*fraction[i])<fabsf(r.distance-route*fraction[nearest])) nearest=i;
        keep::book.door=nearest;
        keep::mark(keep::Saucer);
        r.off=true; r.drop=ground(a+P{route*fraction[keep::book.door],0,830});
        sound("bottles",r.drop,.37f);
    }
    P trail=ground(p+m(-3.93f,0,1.03f));
    if (r.off) {
        P goal=r.drop-m(.3f,0,0);
        if (r.tail.z<p.z+1.59f*M && r.tail.x<p.x) goal=P{r.tail.x,r.tail.y,p.z+1.72f*M};
        trail=ground(mix(r.tail,goal,fminf(1,41/fmaxf(1,flat(goal-r.tail)))));
    }
    float pace=clip01(flat(trail-r.tail)/43);
    float angle=r.off?yaw(r.drop-trail):pi*.5f;
    cat(trail,angle,pace);
    r.tail=trail;
    const bool wait=near(p,5) && w.her.x>p.x+2*M && fabsf(w.her.z-p.z)<1.32f*M;
    if (r.pause>0) --r.pause;
    if (r.stop==4 || r.pause || wait) { r.speed=0; return; }
    float left=route*fraction[r.stop]-r.distance;
    r.speed=fminf(fminf(14*M/108,r.speed+3.1f),sqrtf(6.2f*left));
    if (r.speed>left) r.speed=left;
    int joint=int(r.distance/(M*1.92f));
    r.distance+=r.speed;
    if (joint!=int(r.distance/(M*1.92f))) sound("bottles",p,.33f);
    r.step=ground(a+P{r.distance-2.91f*M,0,0})+up(.236f);
    if (left-r.speed<.1f) {
        ++r.stop; r.pause=112;
        sound("bottles",p);
    }
}

// JOY keep. Stepping off with the bundle is the only way to deliver it.
// The Saturday card belongs to this stand, including after the shift ends.
void papers(float hour,int day) {
    using namespace keep;
    auto& r=w.milk;
    const Part& site=part("pair");
    if(!site.name[0] || flat(w.her-site.p)>100*M) return;
    P front=face(site.yaw)*-1,side=right(front);
    P counter=site.p+front*(.68f*M)+up(1.08f);
    bool open=hour>=4 && hour<7;
    if(open && !has(Posted)) {
        int count=has(Mate)?2:1;
        if(r.live && !has(Parcel)) {
            P behind=r.step+m(.63f,.6f,-.13f);
            for(int i=0;i<count;++i) put("boot",behind+m(0,0,i*.25f),-pi*.5f);
            if(!r.noticed && near(r.step,4)) {
                say(count==2?L"Two of them! Papers, at the far end.":L"There's a boot in with the gold tops. Try the paper stand.",
                    count==2?L"\ub450 \uc9dd\uc774\ub124! \uc800 \ub05d\uc5d0 \uc2e0\ubb38 \uac00\ud310\ub300\uc694.":L"\uae08\uc0c9 \ub69c\uaed1 \uc6b0\uc720 \ud2c8\uc5d0 \uc7a5\ud654\uac00 \uc788\ub124\uc694. \uc2e0\ubb38 \uac00\ud310\ub300\uc5d0 \ub9e1\uaca8 \ubd10\uc694.");
                r.noticed=true;
            }
            if(r.ridden>=15 && w.foot!=cityData.step && near(r.step,5,2) && r.distance>6*M) {
                mark(Parcel); sound("hit_rubber",r.step);
            }
        }
        if(has(Parcel)) {
            bool leave=near(site.p,3.18f,1.5f) && dot(w.her-site.p,front)>0;
            if(leave) {
                book.boots=count; book.saturday=edition(day); mark(Posted);
                say(count==2?L"I'll put a card up. Both left, you see.":L"One left boot. I'll put it in on Saturday.",
                    count==2?L"\ucabd\uc9c0\ub97c \ubd99\uc77c\uac8c\uc694. \ub458 \ub2e4 \uc67c\ubc1c\uc774\ub124\uc694.":L"\uc67c\ubc1c \uc7a5\ud654 \ud55c \uc9dd. \ud1a0\uc694\uc77c\uc5d0 \ub0b4\uac78\uac8c\uc694.");
                sound("hit_rubber",counter);
            } else if(w.walk) {
                for(int i=0;i<count;++i) put("boot",w.her+w.dir*(98+i*99.f)+right(w.dir)*149+up(.45f),yaw(w.dir));
            }
        }
    }
    if(open) actor(9,"man",ground(site.p+front*624+side*609),yaw(w.her-site.p),has(Posted)?ActNod:ActPapers,Plain,has(Posted));
    if(has(Posted)) for(int i=0;i<book.boots;++i) put("boot",counter+side*(425-i*116.f),site.yaw+2);
    if(book.boots && book.saturday==day && flat(w.her-site.p)<36*M) {
        P board=site.p+front*453+up(.65f);
        put(book.boots==2?"pair":"single",board,site.yaw,0,-.037f);
        if(near(board,2.8f) && !r.read && !w.talk) {
            say(book.boots==2?L"Would the owner of two left boots please call.":L"Would the owner of one left boot please call.",
                book.boots==2?L"\uc67c\ubc1c \uc7a5\ud654 \ub450 \uc9dd\uc758 \uc8fc\uc778\uaed8\uc11c\ub294 \uc5f0\ub77d \ubc14\ub78d\ub2c8\ub2e4.":L"\uc67c\ubc1c \uc7a5\ud654 \ud55c \uc9dd\uc758 \uc8fc\uc778\uaed8\uc11c\ub294 \uc5f0\ub77d \ubc14\ub78d\ub2c8\ub2e4.");
            r.read=true;
        }
    }
}
void washer(float hour) {
    auto& r=w.wash;
    P start=site("sheet"),man=site("hose");
    bool working=hour>=22 || hour<2.5f;
    power("washA",working?1.f:0.f); power("washB",working?1.f:0.f);
    if (flat(w.her-start)>55*M) return;
    int row=cityData.wash;
    const P end=point(row,int(cityData.table.row[row].count)-1);
    if (working) {
        put("sheet",start);
        put("stand",ground(site("washA")));
        put("stand",ground(site("washB")),pi);
        put("hose",man);
        actor(5,"sweeper",man,r.kick>=0?yaw(end-man):pi*.59f,r.kick>=0?ActSweep:r.won?ActLaughLow:ActHandsOn,r.won?Plain:Hose,r.won);
        if (!r.won) {
            float a=.42f+.44f*sinf(.069f*w.age);
            P tip=man+m(.38f,.91f,.45f);
            put("jet",tip,a);
            put("spray",ground(tip+right(face(a))*490),w.age*.49f);
            if (near(start,10) && w.age%71==0) sound("gutter",tip,.33f);
        }
        if (r.t<0 && (near(start,4.3f) || w.foot==row)) { r.t=0; sound("hit_water",start); }
    }
    if (r.t<0 && !working) return;
    if (r.t>=0 && r.t<230) ++r.t;
    if (w.foot==row && r.t<157) {
        if (!r.raced) sound("hit_water",w.her);
        r.raced=true;
    }
    if (r.raced && r.t<172 && near(end,1.85f)) {
        if (!r.won) sound("hit_wood",end);
        r.won=true; keep::mark(keep::Won);
    }
    float f=clip01(r.t/174.f);
    P p=ground(mix(start,end,f))+m(.43f+.11f*sinf(7*f),.02f,0);
    put("crate",p,.33f*sinf(f*15),.061f*sinf(pi*f*19));
    float leap=clip01((r.t-170)/37.f);
    for (int i=0;i<3;++i) {
        P fruit=p+m((i-1)*.17f,.05f,0);
        if (i==0 && r.won) {
            P loose=ground(end-m(.39f,0,.61f));
            fruit=mix(fruit,loose,leap)+up(.39f*sinf(pi*leap));
            if(working && leap==1 && r.kick<0 && near(loose,.74f,.5f) &&
               dot(w.dir,start-end)>8*M && dot(w.her-w.last,w.dir)>5) {
                r.kick=0;
                sound("hit_wood",fruit,.24f);
            }
            if(r.kick>=0) {
                float roll=clip01(r.kick/121.f);
                fruit=ground(mix(loose,man+m(.23f,0,-.63f),1.35f*roll-.35f*roll*roll))
                      +up(.29f*fabsf(sinf(6*pi*roll))*powf(1-roll,4));
                if(r.kick==121) {
                    keep::mark(keep::Orange); sound("hit_wood",fruit);
                    say(L"Back in stock.",L"\ub2e4\uc2dc \uc785\uace0\ub410\ub124\uc694.");
                }
                if(r.kick<140) ++r.kick;
            }
        }
        put("orange",fruit);
    }
}

void outage(bool night) {
    auto& r=w.cut;
    const P ladder=site("post3"),start=site("post0"),end=site("post5");
    bool local=night && flat(w.her-ladder)<92*M;
    if (local && r.t<0 && (near(start,16,5) || near(end,16,5) || near(ladder,21,6))) {
        r.t=0; r.back=w.her.z>ladder.z;
    }
    if (r.t>=0 && r.t<560) ++r.t;
    // Far to near. If she turns back into the dark her footsteps bring
    // the whole circuit back early, starting over her other shoulder.
    if (r.t>=115 && r.t<228 && near(ladder,5,4)) r.t=228;
    for (int i=0;i<6;++i) {
        const char* line[]={"line0","line1","line2","line3","line4","line5"};
        const char* post[]={"post0","post1","post2","post3","post4","post5"};
        const auto& pole=part(post[i]);
        int j=r.back?i:5-i;
        int off=18+24*j,on=229+16*(5-j);
        bool dark=local && r.t>=off && r.t<on;
        if(local && i==3 && r.sorry && ((r.after>=115 && r.after<123) || (r.after>=134 && r.after<142))) {
            dark=true;
            if(r.after==115 || r.after==134) sound("shutter",pole.p,.34f);
        }
        power(line[i],dark?0.f:1.f);
        stage.switches[stage.count-1].post=pole.tint;
        if (dark) put("dark",pole.p,pole.yaw,0,0,part("dark").yaw);
        if (local && (r.t==off || r.t==on)) sound("shutter",pole.p,.28f);
    }
    if (!local) return;
    put("ladder",ladder);
    put("box",ground(ladder+m(-.51f,0,.59f)),2.45f);
    solid(ladder-m(.96f,0,0),ladder,.3f,1.4f);
    solid(ladder+m(-.62f,1.4f,0),ladder+up(1.4f),.3f,2.36f);
    if (r.sorry && r.after<168 && (r.after<114 || r.t>=310)) ++r.after;
    float swing=ease((r.after-144)/24.f);
    if (r.after==168) keep::mark(keep::Power);
    put("cover",ladder+m(-.29f,2.89f,-.165f),-1.92f*(1-swing));
    bool here=near(ladder,7,4);
    if (here && r.t>46 && !r.sorry) {
        r.sorry=true;
        say(L"Sorry. Thought you'd be past by now.",L"\ubbf8\uc548\ud574\uc694. \ubc8c\uc368 \uc9c0\ub098\uac00\uc2e0 \uc904 \uc54c\uc558\uc5b4\uc694.");
    }
    P man=ladder+m(-.57f,1.44f,0);
    bool apology=here && r.sorry && r.after<114;
    actor(6,"builder",man,apology?yaw(w.her-man):pi*.5f,apology?ActSorry:swing==1?ActWatch:ActHigh,
          apology || swing==1?Plain:Repair,apology);
}

void roof() {
    auto& r=w.roof;
    P a=site("paper"),b=site("fold");
    if (flat(w.her-a)>45*M) return;
    const P lamps[]={a+m(0,0,-.81f),b+m(0,0,.81f)};
    for (P p:lamps) { put("rooflamp",p); glow(p+up(.54f),6.1f,1.34f); }
    if (r.t<0 && near(a,5,4)) { r.t=0; sound("flapboard",a,.32f); }
    if (r.t>=0 && r.t<421) ++r.t;
    if (r.t>39 && r.t<=221 && near(b,2.4f,2) && !r.saved) {
        r.saved=true; keep::mark(keep::Bird); sound("hit_cloth",b);
    }
    for (int i=0;i<3;++i) {
        float f=clip01((r.t-20-i*27)/144.f),back=clip01((r.t-221-i*17)/156.f);
        P p=mix(a,b,f-back)+up(.041f+2.24f*sinf(pi*(f-back)))+m(-1.36f*sinf(2*pi*f)+1.23f*sinf(pi*back),0,.47f*(i-1));
        if (r.saved && i>0) p=mix(p,b+m(0,.04f,.47f*(i-1)),ease(back));
        if (r.saved && !i) {
            float land=ease((r.t-263)/155.f);
            p=mix(p,site("breadvan")+m(.72f,1.807f,0),land)+up(2*sinf(pi*land));
        }
        float turn=(r.saved && i?0:pi*ease((r.t-196)/28.f))+sinf(2*pi*f);
        put("paper",p,turn,0,0,1.26f);
        for (int j:{-1,1}) put("fold",p+up(.103f),turn+(j<0?pi:0),0,.29f+.56f*sinf(w.age*.27f+i)*sinf(pi*(f-back)),1.26f);
    }
}
void quay() {
    auto& r=w.quay;
    P basket=site("pail"),lamp=site("lamp");
    if (flat(w.her-lamp)>58*M) return;
    P man=ground(mix(basket,lamp,.5f));
    if (r.t<0 && near(man,8)) { r.t=0; sound("slap",man); }
    if (r.t>=0 && r.t<540) ++r.t;
    if (r.t>140 && r.t<330 && near(basket,1.74f) && w.still && !r.helped) {
        r.helped=true; keep::mark(keep::Mate);
        say(L"Hang on. I've got the other foot.",L"\uc7a0\uae50\ub9cc\uc694. \ubc18\ub300\ucabd\ub3c4 \uac78\ub838\uc5b4\uc694.");
    }
    put("lamp",lamp); glow(lamp+up(.17f),4.35f,1.37f);
    put("pail",basket);
    if(keep::has(keep::Parcel)) return;
    int t=r.t;
    bool pulling=(t>=38 && t<167) || (r.helped && t>=331 && t<464);
    actor(7,"docker",man,-pi*.5f,pulling?ActHandsOn:t>=0 && t<38?ActReach:ActWatch,
          pulling?Haul:t>=0 && t<38?Cast:Plain,r.helped);
    P rod=man+m(-.41f,1.13f,.07f);
    float tip=.06f*sinf(.094f*t);
    put("rod",rod,0,0,tip);
    P hook=rod+m(-2.76f*cosf(tip)-.88f*sinf(tip),.88f*cosf(tip)-2.76f*sinf(tip),0);
    int second=t>=295?1:0;
    float rise=ease((t-39-296*second)/79.f);
    if (second && !r.helped) rise=0;
    float slack=8.23f-7.58f*rise;
    if (!second) slack+=7.58f*ease((t-202)/89.f);
    put("line",hook,0,0,0,slack);
    for (int i=0;i<1+int(r.helped);++i) {
        int s=t-296*i;
        if (s<42) continue;
        if (s==97) sound("hit_water",hook-up(2));
        float f=ease((s-121)/54.f);
        P end=ground(basket+m(i?.76f:.31f,0,i?.86f:.21f));
        float tipOver=i?ease((s-163)/15.f):0;
        P shoe=mix(hook-up(slack+.38f),end,f)+up(1.05f*sinf(pi*f)+.098f*tipOver);
        put("boot",shoe,i?pi-.78f*tipOver:-2.78f,.29f*(1-f)*sinf(s*.16f),.12f*sinf(pi*f*5)-tipOver*pi*.5f);
        if (s==175) sound("hit_rubber",end);
    }
}
bool clear(P p) {
    unsigned x=unsigned(int(p.x/256)),z=unsigned(int(p.z/256));
    if (!cityData.surf || unsigned(x)>=cityData.width || unsigned(z)>=cityData.width) return false;
    unsigned land=cityData.surf[x*cityData.width+z];
    return !(land&24) && (land&7)!=cityphys::WATER && cityphys::space(p.x,p.y+18,p.z,4*M,162);
}
// JOY keep. The bike remains a working bicycle until the owner actually takes it.
int borrowed=-1;
bool basket(float hour) {
    auto& r=w.lost;
    if(!r.taken || keep::has(keep::Gone)) return false;
    const Part& cycle=part("cycle");
    if(!cycle.name[0]) return false;
    float a=cycle.yaw;
    P p=cycle.p;
    P rim=p+face(a)*248+up(.96f);
    if(!r.tied && (r.t<284 || (r.t<520?!near(rim,2.64f,1.5f):!close(r.end,p,1.8f)))) return false;
#ifndef NIGHT_OFFLINE
    if(r.ride<0) {
        float pos[3],q[4];
        if(!cityphys::where(int(cycle.tint),pos,q) || flat(vec(pos)-p)>.42f*M) { r.tied=false; return false; }
    }
#endif
    if(!r.tied) {
        r.tied=true; r.t=520; keep::mark(keep::Moon);
        sound("hit_cloth",rim);
    }
    if(r.t<800) ++r.t;
    if(hour>=6 && hour<7 && r.ride<0 && r.t>565) {
#ifndef NIGHT_OFFLINE
        if(cityphys::take(int(cycle.tint))) { borrowed=int(cycle.tint); r.ride=0; }
#else
        r.ride=0;
#endif
    }
    if(r.ride>=0) {
        float distance=std::min(19.f,std::max(0,r.ride-22)*.092f);
        // Past the milk crate, down the lane between the parked cars.
        P start=p;
        auto lane=[&](float s) { return start+m(.094f*s+.48f*ease(s/5),0,-.99f*s); };
        a=yaw(lane(distance+.05f)-lane(distance));
        p=ground(lane(distance));
        if(distance>=19 && flat(p-w.her)>29*M) { keep::mark(keep::Gone); return true; }
        actor(8,"woman",p,a,ActChairStill,Plain,true);
        auto& rider=w.cast[8].body;
        rider.now.motion[1]=distance*M/340;
        rider.now.motion[2]=-1; rider.now.motion[3]=-2;
        rider.now.injury[3]=1-ease((r.ride-19)/14.f)+ease((distance-18)/1.f);
        if(!r.ride) rider.was=rider.now;
        rim=p+face(a)*248+up(.96f);
#ifndef NIGHT_OFFLINE
        stage.kind=int(part("paint").yaw); stage.tint=part("paint").tint;
        auto& bike=stage.bicycle;
        bike.p[0]=p.x+kX*1024; bike.p[1]=2560-p.y; bike.p[2]=p.z+kZ*1024;
        bike.yaw=a; bike.stand=0;
        bike.crank=rider.now.motion[1]; bike.front=bike.rear=distance/.342f;
#endif
        if(!r.ride) say(L"That'll save me putting the light on.",L"\ub355\ubd84\uc5d0 \ubd88\uc744 \uc548 \ucf1c\ub3c4 \ub418\uaca0\ub124\uc694.");
        if(distance<19) ++r.ride;
    }
    P tied=rim+up(.98f);
    r.at=r.t>=600?tied:mix(r.at,tied,.16f);
    if(flat(p-w.her)<65*M) put("moon",r.at,.36f*sinf(.042f*w.age));
    return true;
}
void wander() {
    auto& r=w.lost;
    if (r.t<0) {
        if (w.age%1500!=331 || !w.walk || w.foot>=0 || !close(w.her,ground(w.her),1,.2f)) return;
        P a=ground(w.her+w.dir*(7*M)+right(w.dir)*201),b=ground(w.her+w.dir*(1.2f*M));
        for (int i=0;i<=14;++i) if (!clear(mix(a,b,i/14.f))) return;
        r.from=a; r.end=b; r.t=0;
    }
    if (flat(r.at-w.her)>58*M && r.t) {
        if (r.t<284 && !r.taken) r={};
        else { r.t=800; r.at=r.end+up(.99f); }
        return;
    }
    int t=r.t;
    if (t<800) ++r.t;
    float f=ease(t/157.f);
    P p=mix(r.from,r.end,f)+up(2.91f-1.4f*f+.28f*sinf(t*.046f));
    if (!r.taken && t>61 && t<284 && near(p-up(1.53f),1.62f,1.4f)) {
        r.taken=true; r.end=ground(p); r.t=284; sound("hit_cloth",p);
    }
    if (r.taken && t>=284 && t<520) {
        P h=ground(w.her-w.dir*261+right(w.dir)*191);
        if (clear(h) && close(h,w.her,1.6f,.61f)) r.end=mix(r.end,h,.17f);
        else r.t=520;
        p=mix(r.at,r.end+up(2.06f+.21f*sinf(t*.08f)),.24f);
    }
    if (t>=(r.taken?520:284)) {
        float down=ease((t-(r.taken?520:284))/73.f);
        p=mix(r.at,r.end+up(.99f),down);
    }
    r.at=p;
    put("moon",p,.72f*sinf(t*.042f),.07f*sinf(.053f*t));
    if (t>=284) put("ring",r.end+up(.012f),0,0,0,1.35f);
}
} // namespace
void open(toys::Sections get,const toys::Table& table) {
    w={}; cityData={};
    { std::lock_guard<std::mutex> guard(lock); shown={}; last.count=0; }
    if (!get || !table.count) return;
    size_t n=0;
    const Part* parts=static_cast<const Part*>(get("NGHT",n));
    if (!parts || n%sizeof(Part) || n<59*sizeof(Part)) return;
    for (size_t i=0;i<n/sizeof(Part);++i) if (parts[i].name[15]) return;
    auto& c=cityData;
    c.table=table;
    for (int i=0;i<int(table.count);++i) {
        const auto& t=table.row[i];
        if (t.kind==toys::LIFT) {
            if (!strcmp(t.name,"sea_scaffold")) c.lift=i;
            if (!strcmp(t.name,"sea_brake")) c.brake=i;
            if (!strcmp(t.name,"night_step")) c.step=i;
            if (!strcmp(t.name,"night_roof")) c.roof=i;
        }
        if (t.kind==toys::CHUTE && !strcmp(t.name,"night_runoff")) c.wash=i;
        if (t.kind==toys::WIND && !strcmp(t.name,"night_oven")) c.wind=i;
    }
    if (c.lift<0 || c.brake<0 || c.step<0 || c.roof<0 || c.wash<0 || c.wind<0) { c={}; return; }
    c.parts=parts; c.n=n/sizeof(Part);
    borrowed=-1; keep::book={}; keep::dirty=false; keep::reply=0; loadBook(); // JOY keep
    auto surface=static_cast<const unsigned char*>(get("SURF",n));
    c.width=unsigned(sqrt(double(n)));
    if (size_t(c.width)*c.width==n) c.surf=surface;
}
void delivery(int row,P& at,bool& open) {
    if (row!=cityData.step && row!=cityData.roof) return;
    open=open && w.milk.live;
    at=open?w.milk.step+(point(row)-point(cityData.step)):point(row)-up(120);
}
void contact(const toys::Tick& t) { w.foot=t.row; }
void step(P feet,float a,bool walking,float hour,int day,std::vector<traffic::Obstacle>& seen) {
    if (!cityData.parts) return;
    bool night=hour>=22 || hour<7;
    int date=night?(hour<7?(day+364)%365:day):-1;
    if (w.night!=date) {
        if(borrowed>=0) { cityphys::restore(borrowed); borrowed=-1; }
        w={}; w.night=date;
    }
    morning(day,hour); // JOY keep
    w.last=w.her; w.her=feet; w.dir=face(a); w.walk=walking;
    w.still=walking && close(w.her,w.last,.023f,.04f);
    ++w.age; w.walls=0;
    stage.n=stage.count=stage.lights=stage.jets=0;
    if (w.talk) --w.talk;
    // JOY keep. The porter and the woman at the line use the night caption channel.
    if(keep::reply==keep::Mail) say(L"Just in time. Kept one back for you.",L"\ub531 \ub9de\ucdb0 \uc654\ub124\uc694. \ud558\ub098 \ub0a8\uaca8 \ub1a8\uc5b4\uc694.");
    if(keep::reply==keep::Sock) say(L"Keep an eye out for a red sock.",L"\ube68\uac04 \uc591\ub9d0 \ud55c \uc9dd \ubcf4\uc774\uba74 \uc54c\ub824 \uc918\uc694.");
    keep::reply=0;
    tea(night);
    bakery(hour);
    milk(hour,seen);
    papers(hour,day); // JOY keep
    washer(hour);
    outage(night);
#ifndef NIGHT_OFFLINE
    stage.kind=-1;
#endif
    if (night) { roof(); quay(); if(!basket(hour) && !keep::has(keep::Gone)) wander(); }
    saveBook();
    for (auto& h:w.cast) { h.live=h.show; h.show=false; }
    w.foot=-1;
    std::lock_guard<std::mutex> guard(lock);
    shown.n=stage.n; shown.count=stage.count; shown.lights=stage.lights; shown.jets=stage.jets;
    shown.en=w.talk?w.en:nullptr; shown.ko=w.talk?w.ko:nullptr;
#ifndef NIGHT_OFFLINE
    shown.kind=stage.kind; shown.tint=stage.tint; shown.bicycle=stage.bicycle;
#endif
    std::copy_n(stage.things,stage.n,shown.things);
    std::copy_n(stage.bulbs,stage.lights,shown.bulbs);
    std::copy_n(stage.mist,stage.jets,shown.mist);
    std::copy_n(stage.switches,stage.count,shown.switches);
}
void join(std::vector<city::Person>& out) {
    for (const auto& h:w.cast) if (h.live && out.size()<kPeople) out.push_back(h.body);
}
const wchar_t* caption(bool ko) {
#ifndef NIGHT_OFFLINE
    if (!hum::setting.load()) return nullptr;
#endif
    std::lock_guard<std::mutex> guard(lock);
    return ko?shown.ko:shown.en;
}
void lights(std::vector<city::GuestLamp>& out) {
    std::lock_guard<std::mutex> guard(lock);
    for (int i=0;i<shown.lights && out.size()<2;++i) out.push_back(shown.bulbs[i]);
}
void draw(std::vector<city::Moving>& out) {
    std::lock_guard<std::mutex> guard(lock);
    out.insert(out.end(),shown.things,shown.things+shown.n);
#ifndef NIGHT_OFFLINE
    if(shown.kind>=0) two_draw(out,shown.bicycle,shown.kind,shown.tint,174,1);
    for (int i=0;i<shown.count;++i) {
        const auto s=shown.switches[i];
        if (i<last.count && last.switches[i].row==s.row && last.switches[i].power==s.power) continue;
        city::lamp_power(s.row,s.power);
        if (s.post!=~0u) city::hide(s.post,s.power==0);
        last.switches[i]=s;
    }
    last.count=shown.count;
#endif
}
int steam(fight::Fleck* out,int room) {
    std::lock_guard<std::mutex> guard(lock);
    const int n=(std::min)(room,shown.jets);
    std::copy_n(shown.mist,n,out);
    return n;
}
void nearby(float x0,float z0,float x1,float z1,float low,float high,void* ctx,toys::Visit fn) {
    for (int i=0;i<w.walls;++i) {
        const auto& o=w.wall[i];
        if (o.low>high || o.high<low || o.x[0]<x0-2600 || o.x[0]>x1+2600 || o.z[0]<z0-2600 || o.z[0]>z1+2600) continue;
        fn(ctx,o);
    }
}
} }
