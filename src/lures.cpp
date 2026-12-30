// JOY lure. Local calculations in metres, city units at the edges.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "lures.h"
#include "city_people.h"
#include "city_gunplay.h"
#include "city_physics.h"
#include "keep_hands.h" // JOY keep
#include "keep.h"
#include <algorithm>
#include <mutex>

namespace trmod { namespace lures {
namespace {
using namespace city;
using toys::P;
constexpr float M=434, B=1024/M, pi=3.14159265f;
P operator+(P a,P b) { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
P operator-(P a,P b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
P operator*(P a,float b) { return {a.x*b,a.y*b,a.z*b}; }
P point(const float* p) { return {p[0]/M,p[1]/M,p[2]/M}; }
P up(float y) { return {0,y,0}; }
P east(float yaw) { return {cosf(yaw),0,-sinf(yaw)}; }
P south(float yaw) { return {-sinf(yaw),0,-cosf(yaw)}; }
float len(P p) { return sqrtf(p.x*p.x+p.y*p.y+p.z*p.z); }
float face(P p) { return atan2f(p.x,p.z); }
float clip(float f) { return fminf(1,fmaxf(0,f)); }
float ease(float f) { f=clip(f); return f*f*(3-2*f); }
P ground(P p) { p.y=cityphys::ground(p.x*M,p.y*M+230,p.z*M)/M; return p; }
struct Part { char name[16]; unsigned mesh; P pos; float yaw; };
static_assert(sizeof(Part)==36,"fit_j_lure");
struct Actor { Person body{}; bool live=false,show=false; };
struct Cue { P at; float width; };
struct Dial { P p; float yaw,radius,reach; }; // JOY keep
struct Scene {
    Part parts[64]{};
    int bucket[64]{},next[64]{};
    const Dial* faces=nullptr;
    size_t clocks=0;
    int minute=-1,click=0;
    int count=0;
    Actor actor[7];
    Cue cue[18];
    int n=0;
    P feet;
    unsigned tick=0;
    double seconds=0,freightTime=0; // JOY mend2
    float t=0,wind=0;
    bool day=false;
    float release=-1;
    P previous{};
    float pay=0;
    int wait=0,hold=0;
    float lastWash=0;
    const toys::Tpt* sheave=nullptr;
    unsigned stops=0;
} w;
struct Frame {
    Moving item[224];
    int count=0;
    Part bus[2]{};
    fight::Fleck mist[40];
    int jets=0;
} stage,shown;
std::mutex gate;
unsigned slot(const char* name) {
    unsigned h=0;
    while(*name) h=h*31+unsigned(*name++);
    return h%64;
}
const Part& part(const char* name) {
    for(int j=w.bucket[slot(name)];j;j=w.next[j-1])
        if(!strcmp(name,w.parts[j-1].name)) return w.parts[j-1];
    static const Part empty{};
    return empty;
}
P at(const char* name) { return part(name).pos; }
void cue(P p,float width) {
    if(w.n<18 && len(w.feet-p)<650) w.cue[w.n++]={p,width};
}
Moving item(unsigned mesh,P p,float yaw,float pitch,float roll,float scale) {
    const float a=sinf(yaw*.5f),b=cosf(yaw*.5f),c=sinf(pitch*.5f),d=cosf(pitch*.5f),e=sinf(roll*.5f),f=cosf(roll*.5f);
    return {{p.x*M,p.y*M,p.z*M},{b*c*f+a*d*e,a*d*f-b*c*e,b*d*e-a*c*f,b*d*f+a*c*e},mesh,0xffffffffu,0x6c7572,0,scale};
}
void put(const char* name,P p,float yaw=0,float pitch=0,float roll=0,float scale=1,float far=620) {
    if(stage.count>=224 || len(p-w.feet)>far || scale<.001f) return;
    const auto& r=part(name);
    if(r.name[0]) stage.item[stage.count++]=item(r.mesh,p,yaw,pitch,roll,scale);
}
void fixed(const char* name,float far=190) {
    const auto& r=part(name);
    put(name,r.pos,r.yaw,0,0,1,far);
}
// JOY keep. The escapement kicks just past the mark and settles. On a
// time skip (including a new visit) start at the new minute straight away.
void clocks(float hour) {
    if(!w.clocks) return;
    int minute=int(floorf(hour*60+.0001f))%1440;
    if(w.minute!=minute) {
        w.click=w.minute>=0 && (w.minute+1)%1440==minute?4:0;
        w.minute=minute;
    }
    constexpr float settle[]={0,.02f,.09f,-.13f,-.65f};
    float jump=settle[w.click];
    if(w.click) --w.click;
    const unsigned h=part("hours").mesh,m=part("minutes").mesh;
    for(size_t i=0;i<w.clocks && stage.count<=221;++i) {
        const auto& f=w.faces[i];
        if(len(f.p-w.feet)>fabsf(f.reach)) continue;
        if(f.reach<0) put("works",f.p,f.yaw,0,0,f.radius);
        const P d=south(f.yaw)*f.radius;
        stage.item[stage.count++]=item(h,f.p+d*.024f,f.yaw,0,-hour*pi/6,f.radius);
        stage.item[stage.count++]=item(m,f.p+d*.038f,f.yaw,0,-(minute%60+jump)*pi/30,f.radius);
    }
}
void line(P a,P b,float far=175) {
    if(a.y>b.y) std::swap(a,b);
    P d=b-a;
    if(len(d)<.04f) return;
    put("line",(a+b)*.5f,face(d),atan2f(hypotf(d.x,d.z),d.y),0,len(d)*.1f,far);
}
// JOY keep. Choose the smallest gauge that covers a sample at the far end.
void cord(P a,P b) {
    P d=b-a;
    float length=len(d),range=fmaxf(len(w.feet-a),len(w.feet-b));
    if(length<.02f || range>710) return;
    char name[]="cord0";
    float width=.001f*length;
    while(width<.00132f*range && name[4]<'6') { width*=2; ++name[4]; }
    put(name,(a+b)*.5f,face(d),atan2f(hypotf(d.x,d.z),d.y),0,length*.10015f,710);
}
P grip(int i,P fallback,bool both=false) {
    P l,r;
    if(!w.actor[i].show || !keep::palms(w.actor[i].body,w.seconds,l,r)) return fallback;
    return both?(l+r)*(.5f/M):r*(1/M);
}
void watch(PersonState& q,P p) {
    q.flags|=PersonLooks;
    q.look[0]=p.x*M; q.look[1]=p.y*M; q.look[2]=p.z*M;
}
void actor(int i,const char* dress,P p,P aim,Act act,int motion=0) {
    if(len(p-w.feet)>90) return;
    Actor& a=w.actor[i];
    Person& b=a.body;
    PersonState q{};
    q.p[0]=p.x*M; q.p[1]=p.y*M; q.p[2]=p.z*M;
    q.yaw=face(aim-p); q.act=act; q.manner=MannerPlain;
    q.beach=uint8_t(motion);
    if(len(w.feet-p)<3.8f && act!=ActRun && act!=ActWalk) {
        watch(q,w.feet+up(1.52f)); q.mien=MienJoy; q.felt=195;
    } else watch(q,aim);
    if(!a.live) {
        b.look=uint16_t(people_look(dress,24367+311*i));
        b.wears=people_wears(b.look,287+i); b.now=q;
    }
    if(!a.live || b.now.act!=act || b.now.beach!=q.beach) {
        b.before=b.now.act; b.before_manner=b.now.manner;
    } else q.since=b.now.since+1.f/30;
    float d=len(p-point(b.now.p));
    q.walked=b.now.walked+((act==ActRun || act==ActWalk) && d<.3f?d:0);
    b.was=d<.3f?b.now:q; b.now=q; a.show=true;
}
// Smooth changes of pace leave unequal rests between runs.
float beat(float period,float offset,float wobble) {
    return fmodf(w.t+offset+wobble*sinf(.137f*w.t+offset)+.56f*sinf(.321f*w.t),period);
}
void mason() {
    const auto& r=part("sheers");
    fixed("sheers",615); fixed("skip");
    const float t=beat(33,4,2);
    const float h=w.day?ease(t/11)-ease((t-17)/11):0;
    const float gust=(.55f+w.wind)*sinf(w.t*1.77f);
    P top=r.pos+up(12),cloth=top-up(14.7f-13.4f*h);
    put("sheet",cloth,r.yaw+.15f*gust,.065f*gust,.035f*sinf(w.t*1.3f));
    line(top,cloth+up(1.1f),600);
    if(w.day) {
        cue(cloth-up(4.8f),9.6f);
        actor(0,"builder",r.pos-south(r.yaw)*2.35f,cloth+up(1),h>0 && h<1?ActWork:ActLookUp,h>0 && h<1?int(FolkLowerRope):0);
    }
}
void freight() {
    if(!w.sheave) return;
    // The same clock and marks as the working block. A short sling leaves the
    // bottom hook clear for a rider. Let it swing on past each stop.
    const auto* p=w.sheave;
    float t=float(fmod(w.freightTime,p[w.stops-1].w)); // JOY mend2
    unsigned j=1;
    while(j+1<w.stops && p[j].w<t) ++j;
    P a=point(p[j-1].p),b=point(p[j].p);
    float f=(t-p[j-1].w)/(p[j].w-p[j-1].w);
    P pivot=a+(b-a)*f;
    float wave=.13f*sinf(2.31f*w.t)+.045f*sinf(1.23f*w.t);
    put("arm",pivot,0,0,0,1,300);
    P load=pivot-up(2.03f)+P{wave,0,1.54f+.09f*sinf(w.t*1.52f)};
    put("crate",load,.09f*sinf(w.t*.92f),-.04f*sinf(w.t*1.52f),wave*.47f);
    if(len(a-b)>.1f) cue(load,3.2f);
}
void mail() {
    fixed("rail",330);
    const auto& r=part("rail");
    float t=beat(27,3,1.06f);
    float f=ease(t/10)-ease((t-13)/10);
    P dir=east(r.yaw),mid=r.pos+dir*(30*f-15);
    P clock=at("postclock"),porter=clock+dir*.81f;
    P crossing=w.feet-clock;
    float speed=len(w.feet-w.previous);
    if(w.day && len(crossing)<10 && crossing.z>0 && w.previous.z>w.feet.z &&
       speed>.079f && speed<.34f && !keep::has(keep::Mail)) {
        w.hold=158; keep::mark(keep::Mail);
    }
    if(!keep::has(keep::Mail)) w.hold=0;
    if(w.hold>0) --w.hold;
    put("roller",r.pos-dir*16.41f-up(.13f),r.yaw,0,-fmodf(w.t*3.6f/.144f,2*pi),1,105);
    for(int j=-2;j<=2;++j) {
        float x=30*f-15+j*1.23f;
        if(fabsf(x)>15.56f || (j==-2 && w.hold>0)) continue;
        put("bag",r.pos+dir*x,r.yaw,.03f*sinf(w.t*3+j),.12f*sinf(w.t*3.2f+j*.7f),1,320);
    }
    if(f>0 && f<1) cue(mid-up(1),5.5f);
    if(!w.day || len(r.pos-w.feet)>110) return;
    if(keep::has(keep::Mail)) {
        float lower=ease((34-w.hold)/34.f);
        P forward=east(r.yaw+pi*.5f);
        if(w.hold>0) actor(6,"porter.m",porter,porter+forward,ActServe,FolkTray);
        P spot=porter+forward*.53f;
        P hand=grip(6,spot+up(1.22f),true)-up(.35f)+forward*.095f;
        put("sack",hand+(spot+up(.46f)-hand)*lower,0,0,0,1,90);
        if(w.hold>0) return;
    }
    float run=clip((t-1.25f)/9.55f),walk=clip((t-11)/14.7f);
    P p=ground(r.pos+dir*(21*(run-walk)-10.5f)-up(7));
    bool hurry=run>0 && run<1,back=walk>0 && walk<1;
    actor(1,"docker",p,hurry?p+dir*5:back?p-dir*5:mid,hurry?ActRun:back?ActWalk:ActLookUp,hurry?int(FolkSackRun):0);
    if(hurry) put("sack",p+up(1.49f+.035f*sinf(t*15))+south(r.yaw)*.32f-dir*.14f,r.yaw,0,-1.31f,1,80);
}
void washing() {
    const auto& r=part("window");
    fixed("window",250);
    P foot=at("basket"),top=r.pos+south(r.yaw)*2.8f;
    float t=beat(51,6,2.4f);
    float h=w.day?1-ease(t/19)+ease((t-26)/18):1;
    P p=foot+up(.09f+(top.y-foot.y-1.6f)*h);
    float swing=sinf(h*pi)*sinf(1.1f*w.t);
    p=p+east(r.yaw)*(.26f*swing);
    float yaw=r.yaw+.23f*swing;
    put("basket",p,yaw,0,.05f*swing,1,255);
    line(p+up(1.32f),top,260);
    P lawn=foot+south(r.yaw)*1.08f+east(r.yaw)*.56f;
    if(w.day && len(w.feet-foot)<3.5f && len(w.previous-w.feet)<.024f) {
        if(++w.wait==60) keep::mark(keep::Sock);
    } else w.wait=0;
    if(w.day && t<w.lastWash && keep::has(keep::Sock)) keep::mark(keep::Delivered);
    w.lastWash=t;
    if(w.day && keep::has(keep::Delivered)) {
        P peg=p+east(yaw)*.42f+south(yaw)*.33f+up(.11f);
        P mat=ground(foot+east(r.yaw)*.74f+south(r.yaw)*.41f)+up(.034f);
        float slip=ease((t-17)/2);
        put("stocking",peg+(mat-peg)*slip,yaw,.16f*swing+1.57f*slip,0,1,105);
    }
    float hand=ease((t-20)/3);
    if(t<23 || t>47)
        put("load",p+up(.12f*hand),yaw,0,.05f*swing,t<23?1-.96f*hand:ease((t-47)/2),255);
    if(w.day) {
        if(h>0 && h<1) cue(p+up(.64f),1.32f);
        if(len(lawn-w.feet)<95) {
            P soles=ground(lawn);
            bool full=t>20 && t<49;
            actor(2,"woman",soles,foot+up(1),full?ActServe:ActLookUp,full?int(FolkTray):int(FolkLowerRope));
            if(full) {
                P arms=grip(2,soles+up(1)+south(r.yaw)*(-.31f),true)+up(.032f);
                P towel=p+up(.46f);
                put("towel",towel+(arms-towel)*hand+up(.28f*sinf(hand*pi)),r.yaw,0,0,
                    ease((t-20)/1.4f)*ease((49-t)/2),95);
            }
        }
    }
}

void scout() {
    if(!w.day) return;
    P lawn=at("kite"),hand=lawn+P{.22f,1.31f,.35f};
    if(len(lawn-w.feet)<4 && len(w.previous-w.feet)>.075f && len(w.previous-w.feet)<.4f) w.pay=1;
    w.pay=fmaxf(0,w.pay-.006f);
    float wind=.32f+w.wind,turn=sinf(w.t*.37f)+.42f*sinf(w.t*.98f);
    P kite=hand+P{-12+turn*9,64+wind*7+4*sinf(w.t*.28f),33+12*wind+5*sinf(w.pay*pi)};
    actor(3,"woman",lawn,kite,ActLookUp,FolkLowerRope);
    hand=grip(3,hand);
    P a=hand;
    P bow={-1,-2-1.4f*sinf(pi*w.pay),1};
    for(int i=1;i<=5;++i) {
        float f=i*.2f;
        P b=hand+(kite-hand)*f+bow*(4*f*(1-f));
        cord(a,b);
        a=b;
    }
    const float yaw=.33f+turn*.37f,pitch=.24f,roll=-turn*.25f;
    P tail=kite+(east(yaw)*sinf(roll)-up(cosf(roll)*cosf(pitch))+south(yaw)*(cosf(roll)*sinf(pitch)))*2.7f;
    put("kite",kite,yaw,pitch,roll);
    put("tail",tail,.37f,.37f,.26f*sinf(w.t*.91f));
    cue(kite-up(3),10);
}
void copper() {
    P p=at("vent")+up(.29f);
    fixed("vent");
    float t=beat(24,5,2.5f);
    float rise=w.day?ease(t/.66f)-ease((t-6)/.89f):0;
    put("gate",p+P{0,0,-.415f},0,1.27f*rise,0,1,180);
    if(!w.day) return;
    if(rise>0 && len(p-w.feet)<260) for(int j=0;j<6;++j) {
        float a=j*.19f;
        P q=p+P{a*a*.9f,a*1.86f,.09f*a*sinf(w.t*5)};
        stage.mist[stage.jets++]={{q.x*M,q.y*M,q.z*M},0,{0,1,0},(.43f+a)*M,
            {.84f,.86f,.9f},rise*(.62f-.32f*a),a,3,0,0};
    }
    for(int i=0;i<32;++i) {
        float a=t-i*.19f;
        if(a<=0 || a>=10) continue;
        float r=(.27f+a*.69f)*ease((10-a)/4);
        P q=p+P{(.7f+2*w.wind)*a+.54f*sinf(i*1.7f)*a,5.8f*a-.19f*a*a,.4f*a*cosf(i*1.2f)};
        // Reuse soft, curling dust sprites. They require no extra depth copy.
        if(len(q-w.feet)<600 && stage.jets<40) {
            float alpha=.56f*ease(a*3)*ease((10-a)/5);
            stage.mist[stage.jets++]={{q.x*M,q.y*M,q.z*M},0,{0,1,0},(.28f+1.51f*r)*M,
                {.82f,.84f,.88f},alpha,a,10,0,0};
        }
        if(i==12 && a>2 && a<8) cue(q,12);
    }
}
void birds() {
    if(!w.day) return;
    // From the loft, over the north road, home by the coast. Climb first
    // to clear the stacks. Fold back together on the last turn for home.
    const P loft=at("flight0");
    fixed("sill",115);
    put("late",at("late"),-1.17f+.25f*sinf(w.t*1.83f),-.13f*ease(sinf(w.t*3)),0,1.24f,95);
    struct Mark { float t; P p; };
    const Mark mark[]={
        {0,loft},{7,loft+P{-48,73,4}},{30,{280*B,111,448*B}},
        {60,{79*B,122,370*B}},{81,{20*B,124,219*B}},
        {105,{64*B,130,58*B}},{126,{187*B,116,163*B}},
        {150,{230*B,126,307*B}},{173,{424*B,136,378*B}},
        {183,loft+P{20,74,-43}},{191,loft}};
    if(w.release>w.t) w.release=-1; // The town tick wrapped during this flight.
    float t=w.release>=0?fmodf(w.t-w.release+207,207):beat(207,12,2.8f);
    if(len(w.feet-loft)<5 && t>=191) w.release=w.t;
    if(t>=191) {
        put("flight0",loft,0,0,0,.21f,160);
        return;
    }
    int j=1; while(j<10 && mark[j].t<t) ++j;
    float f=(t-mark[j-1].t)/(mark[j].t-mark[j-1].t);
    const P a=mark[j-1].p,b=mark[j].p;
    const P l=(b-mark[std::max(0,j-2)].p)*.5f,r=(mark[std::min(10,j+1)].p-a)*.5f;
    P centre=a+(b-a)*ease(f)+(l*(1-f)-r*f)*(f*(1-f));
    float spread=ease(t/4)*ease((191-t)/4);
    float yaw=face((b-a)*(6*f*(1-f))+l*((1-f)*(1-3*f))+r*(f*(3*f-2)))+pi;
    if(len(centre-w.feet)>625) return;
    for(int i=0;i<4;++i) {
        float bank=.45f*sinf(w.t*1.31f+i);
        P d=east(yaw)*((i-1.5f)*5.2f+1.35f*sinf(w.t+i))+up(2.48f*sinf(w.t*.76f+i))+south(yaw)*(3.3f*cosf(.62f*w.t+i));
        put(i==0?"flight0":i==1?"flight1":i==2?"flight2":"flight3",centre+d*spread,yaw,0,bank,.19f+.81f*spread);
    }
    if(spread>.6f) cue(centre,22);
}
float trip(float length,float wait) {
    float t=float(fmod(w.seconds,2*(length+wait)));
    float f=clip((t-wait)/length)-clip((t-length-2*wait)/length);
    float e=.4f/length;
    if(f<e) f=f*f*(2-f/e)/e;
    if(1-f<e) { float r=1-f; f=1-r*r*(2-r/e)/e; }
    return f;
}
void tether(bool fair) {
    const char* name=fair?"fair":"beach";
    P base=at(name),p=base+up((fair?78.f:67.f)*trip(fair?29.f:24.f,7));
    float wave=sinf(.52f*w.t+base.x)+.37f*sinf(w.t*1.19f);
    put(name,p,0,0,0,1,310);
    put(fair?"fair_silk":"beach_silk",p+P{.23f*wave,0,0},.046f*sinf(w.t*.44f),.012f*wave,.046f*wave);
    float burn=beat(8,fair?2.f:4.f,.81f);
    if(burn<2.3f) put("flame",p+up(3.44f),0,0,0,(.77f+.14f*sinf(w.t*24))*ease(burn*4)*ease((2.3f-burn)*4),260);
    line(base+P{-1.07f,-.23f,0},p+P{-1,0,0},300);
    P hook=p+P{1,.66f,.94f},rope=base+P{1.95f,1.18f,1.34f};
    if(w.day && len(base-w.feet)<85) {
        P grass=ground(base+P{1.95f,0,1.34f});
        float height=(p.y-base.y)/(fair?78.f:67.f);
        int keeper=fair?4:5;
        actor(keeper,"builder",grass,hook,ActWork,FolkLowerRope);
        rope=grip(keeper,rope);
        P coil=ground(grass+P{.86f,0,.18f})+up(.026f);
        float turns=1+7*(1-height);
        for(int j=0;j<turns;++j) put("coil",coil+up(.047f*j),0,0,0,clip(turns-j),72);
        cord(coil+P{-.31f,.047f*turns,0},rope);
        auto mark=fair?keep::Fair:keep::Beach;
        if(len(grass-w.feet)<3 && height<.06f) keep::mark(mark);
        if(keep::has(mark)) put("tie",coil+up(.047f*turns),0,0,0,1,65);
    }
    if(len(base-w.feet)<96) cord(rope,hook);
    else line(rope,hook,300);
    cue(p+up(15),20);
}
// A banner tow. On the home straight the wings dip over the big dipper.
// The tail follows the same turn a moment later.
P circuit(float t) {
    constexpr P path[]={
        {333*B,76,42*B},{430*B,148,106*B},{567*B,166,194*B},
        {600*B,158,345*B},{547*B,154,483*B},{411*B,142,577*B},
        {248*B,144,591*B},{93*B,140,590*B},{-29*B,157,536*B},
        {-76*B,157,405*B},{-68*B,148,261*B},{-43*B,140,124*B},
        {10*B,142,19*B},{114*B,153,-60*B},{245*B,143,-53*B},
        // The second pass goes inland, over the market and the brewery.
        {342*B,191,-22*B},{437*B,171,114*B},{476*B,153,279*B},
        {311*B,181,331*B},{173*B,180,322*B},{64*B,190,247*B},
        {152*B,202,193*B},{275*B,157,201*B},{335*B,159,101*B},
        {217*B,160,41*B},{218*B,143,-57*B}
    };
    constexpr int n=sizeof(path)/sizeof(*path);
    float u=fmodf(t+n*10,n*10.f)*.1f;
    int i=int(u)%n;
    float f=u-floorf(u);
    P a=path[i],b=path[(i+1)%n];
    P l=(b-path[(i+n-1)%n])*.5f,r=(path[(i+2)%n]-a)*.5f;
    return a+(b-a)*ease(f)+(l*(1-f)-r*f)*(f*(1-f));
}
void fly() {
    if(!w.day) return;
    float t=beat(260,1,.79f);
    P p=circuit(t),d=circuit(t+.1f)-circuit(t-.1f);
    float yaw=face(d)+pi;
    float bank=remainderf(face(circuit(t+2)-p)-face(p-circuit(t-2)),2*pi);
    if(len(p-w.feet)>620) return;
    put("plane",p,yaw,atan2f(d.y,hypotf(d.x,d.z)),1.12f*bank+.12f*sinf(t*2));
    P tail=circuit(t-1.35f)-p;
    float turn=clip(fabsf(bank)*1.8f);
    P aft=p+tail*((34-10*turn)/fmaxf(1,len(tail)))-up(6+turn*4);
    float a=face(p-aft)-pi*.5f;
    float size=1.31f+.31f*turn;
    put("banner",aft,a,0,0,size,670);
    float pitch=atan2f(d.y,hypotf(d.x,d.z));
    P tow=p-(south(yaw)*cosf(pitch)+up(sinf(pitch)))*5.1f;
    P bridle=aft+east(a)*(9*size+3);
    cord(tow,bridle);
    for(float y:{-2.3f,2.3f}) cord(bridle,aft+(east(a)*8.71f+up(y))*size);
    cue(aft,20);
}
void wind() {
    float t=trip(17.8f,4);
    P p=at("rag")+up(t*59.1f)+P{1.24f,.94f,0};
    float a=.31f*sinf(w.t*1.39f)+.17f*cosf(w.t*.52f);
    put("rag",p,-.56f+a,.22f+.21f*w.wind,.11f*a);
    cue(p-up(2),7);
    fixed("mast",330);
    P pole=at("mast")+up(11);
    put("sock",pole,1.24f+a,.54f+.95f*w.wind+.13f*sinf(w.t*2.4f));
    cue(pole-up(2),6);
}
} // namespace

void open(toys::Sections get,const toys::Table& table) {
    w={};
    std::lock_guard<std::mutex> hold(gate);
    shown.count=shown.jets=0; shown.bus[0]={}; shown.bus[1]={};
    size_t bytes=0;
    auto p=get?static_cast<const Part*>(get("LURE",bytes)):nullptr;
    if(!p || bytes%sizeof(Part) || bytes>sizeof(w.parts)) return;
    w.count=int(bytes/sizeof(Part));
    for(int i=0;i<w.count;++i) {
        w.parts[i]=p[i]; w.parts[i].name[15]=0;
        w.parts[i].pos=p[i].pos*(1/M);
        unsigned key=slot(w.parts[i].name);
        w.next[i]=w.bucket[key]; w.bucket[key]=i+1;
    }
    for(size_t i=0;i<table.count;++i) {
        const auto& t=table.row[i];
        if(t.kind==toys::LIFT && !strcmp(t.name,"dq_sheave")) { w.sheave=table.point+t.first; w.stops=t.count; }
    }
    shown.bus[0]=part("bus_double"); shown.bus[1]=part("bus_single");
    w.faces=static_cast<const Dial*>(get("DIAL",bytes)); // JOY keep
    if(w.faces && bytes%sizeof(Dial)==0 && bytes<=96*sizeof(Dial)) w.clocks=bytes/sizeof(Dial);
}
void clock(double seconds,double freightTime) { // JOY mend2
    w.seconds=fmax(0.,seconds);
    w.freightTime=freightTime<0?w.seconds:freightTime;
}
void step(P feet,float hour,float gust) {
    if(!w.count) return;
    ++w.tick; w.previous=w.feet;
    w.feet=feet*(1/M); w.t=float(w.tick%2592000)/30; w.wind=clip(gust);
    w.day=hour>=6 && hour<20;
    stage.count=stage.jets=w.n=0;
    clocks(hour); // JOY keep
    mason(); freight(); mail(); washing();
    scout(); copper(); birds(); tether(true); tether(false); wind(); fly();
    for(auto& a:w.actor) { a.live=a.show; a.show=false; }
    std::lock_guard<std::mutex> hold(gate);
    shown.jets=stage.jets;
    std::copy_n(stage.mist,stage.jets,shown.mist);
    shown.count=stage.count;
    std::copy_n(stage.item,stage.count,shown.item);
}
void glance(unsigned id,float x,float y,float z,float yaw,PersonState& state) {
    if(!w.n || state.flags&(PersonLooks|PersonSpeaks) || state.act!=ActWalk) return;
    unsigned seed=id*2654435761u;
    if((w.tick+(seed>>16))%(303+seed%151)>=34) return;
    P eye{x/M,y/M+1.59f,z/M};
    if(len(eye-w.feet)>30) return;
    float best=.014f;
    const Cue* take=nullptr;
    for(int i=0;i<w.n;++i) {
        const auto& c=w.cue[i];
        P d=c.at-eye;
        float r=len(d);
        if(r<12 || r>600 || fabsf(d.y)>r*.56f) continue;
        float a=fabsf(remainderf(face(d)-yaw,2*pi));
        float worth=c.width/(r*(1+a));
        if(a<1.21f && worth>best) { take=&c; best=worth; }
    }
    if(!take) return;
    P start=eye*M,end=take->at*M;
    auto ray=cityphys::ray(&start.x,&end.x,cityphys::SEE_FIXED);
    if(!ray.hit || (1-ray.t)*len(eye-take->at)<.6f) watch(state,take->at);
}
void join(std::vector<Person>& out) {
    for(auto& a:w.actor) if(a.live && out.size()<kPeople) out.push_back(a.body);
}
void draw(std::vector<Moving>& out) {
    std::lock_guard<std::mutex> hold(gate);
    out.insert(out.end(),shown.item,shown.item+shown.count);
}
int steam(fight::Fleck* out,int room) {
    std::lock_guard<std::mutex> hold(gate);
    int n=std::min(room,shown.jets);
    std::copy_n(shown.mist,n,out);
    return n;
}
void rack(std::vector<Moving>& out,int model,const float* p,float yaw,float pitch,float lean) {
    std::lock_guard<std::mutex> hold(gate);
    for(const auto& bus:shown.bus) if(bus.name[0] && int(bus.yaw)==model) {
        Moving m=item(bus.mesh,point(p),yaw,-pitch,-lean,1);
        float a=m.q[0],b=m.q[1];
        m.q[0]=-m.q[2]; m.q[1]=m.q[3]; m.q[2]=a; m.q[3]=-b;
        out.push_back(m);
    }
}
} }
