// The closed line. All distances on this side of the hooks are room metres.
#include "beasts_pose.h"
#include "charge.h"
#include <cstring>
#include <mutex>

namespace trmod::city::beasts {
namespace {
constexpr float dt=1.f/30;
enum Mode { Waiting, Hunting, Warning, Rest, Falling, Heap, Lifting, Offer, Gone };
struct Spring {
    float speed=0;
    void pull(float& x,float goal) {
        speed=.78f*speed+.096f*(goal-x);
        x+=speed;
    }
};
struct Beast : Pose {
    int n=0, id=0, ticks=0, cooldown=0, hp=0, stun=0;
    Mode mode=Waiting;
    V home, target;
    int trail=0, safe=0, chase=0, delay=0;
    float flank=0;
    bool noticed=false, revived=false, swimming=false;
    int sights=0, blow=0, shield=-1, shy=0;
    float previousSpeed=0;
    bool charged=false;
    Spring skirt[2], sleeve[2], fringe[16];
    void set(Mode m) { mode=m; ticks=0; }
    void play(Clip a,float t) {
        if (act!=a) { before=act; last=time; blend=0; act=a; }
        blend=sat(blend+.132f);
        time=t;
    }
};
struct Scene {
    int room=-1, count=0, clock=0, round=0;
    bool finale=false, bench=false, done=false, nearHer=false;
    float spare=0;
    bool roof=false;
    V hook;
    V her, eye, lastHer, sound;
    int heard=0, section=0, holes=0;
    V track[32];
    int bite=0;
    bool running=false;
    Pose hole[plates];
    World w{};
    Beast list[limit];
} s;
// Reverse the actual path on the way home, including turns round crates.
V paths[limit][660];
unsigned glimpsed=0;
Hooks h;
Picture shared;
std::mutex gate;
bool seated(const Beast& b) {
    return s.bench && b.kind==Coat && !b.revived && (b.mode==Waiting || b.mode==Lifting);
}
void publish() {
    std::lock_guard<std::mutex> lock(gate);
    shared.room=s.room;
    shared.count=0;
    for (int i=0;i<s.count;++i) {
        const Beast& b=s.list[i];
        if (b.mode==Gone || (b.kind==Fish && !b.swimming)) continue;
        Pose& p=shared.pose[shared.count++];
        p=b;
        if (b.kind==Fish) p.opening=b.mode==Warning?ease(b.ticks*.17f):0;
        if (seated(b)) p.p=b.p+seat(b.yaw,b.folded);
        if (b.kind==Inspector && b.mode==Offer) {
            Pose& tokens=shared.pose[shared.count++];
            tokens=b;
            tokens.extra=Tokens;
        }
        if (b.kind==Inspector && b.folded>.64f) { p.kind=Coat; p.act=Stand; p.blend=1; }
    }
    if (s.roof) hang(shared,s.hook);
    for (int j=0;j<std::min(s.holes,plates);++j) shared.pose[shared.count++]=s.hole[j];
}
bool wall(V a,V b) {
    const float x[]={a.x,a.y,a.z},y[]={b.x,b.y,b.z};
    return s.w.wall && s.w.wall(x,y);
}
float ground(V p) { return s.w.floor?s.w.floor(p.x,p.y,p.z):p.y; }
bool lamp(V p) {
    const V a=read(s.w.lamp);
    return s.w.lampReach>0 && len(a-p)<=s.w.lampReach && !wall(a,p);
}
bool at(bool (*fn)(const float*),V p) {
    const float q[]={p.x,p.y,p.z};
    return fn && fn(q);
}
bool light(V p) { return s.w.light || lamp(p) || at(h.lit,p) || charge::rack().lit(p); }
bool seen(V p) {
    const V d=flat(p-s.eye);
    return (h.seen?at(h.seen,p):dot(front(s.w.yaw),d)>.54f*len(d)) && !wall(s.eye,p);
}
void event(const char* name,V p) {
    const float q[]={p.x,p.y,p.z};
    if (h.event) h.event(name,q);
}
void harm(Beast& b,int points,float back) {
    static const char* const by[]={"rat","coat","brolly","fish","inspector"};
    const V d=unit(flat(s.her-b.p))*back;
    const float q[]={b.p.x,b.p.y,b.p.z}, push[]={d.x,0,d.z};
    if (h.hurt) h.hurt(points,by[b.kind],q,push);
}
void turn(Beast& b,V d,float rate) {
    if (dot(d,d)>.00001f)
        b.yaw+=std::clamp(remainderf(atan2f(d.x,d.z)-b.yaw,2*pi),-rate,rate);
}
// Sweep to the leading edge, and check both flanks before taking a step.
bool clear(V p,V q,float r) {
    const V lead=unit(flat(q-p))*r, wing=side(lead)*.85f;
    return !wall(p,q+lead) && !wall(p+wing,q+wing) && !wall(p-wing,q-wing);
}
bool walk(Beast& b,V dir,float distance,float r,float step) {
    const V p=b.p;
    dir=unit(flat(dir));
    if (len(dir)<.5f) return false;
    const V across=side(dir)*((b.id&1)?1.f:-1.f);
    for (V d:{dir,unit(dir*.4f+across),unit(dir*.4f-across),across,across*(-1)}) {
        V q=p+d*distance;
        q.y=ground(q+up(step));
        if (!std::isfinite(q.y) || fabsf(q.y-p.y)>step) continue;
        const V lift=up(r);
        if (b.kind==Rat) {
            if (charge::rack().lit(q) || lamp(q+lift) || wall(p+lift,q+lift+d*r)) continue;
        } else if (!clear(p+lift,q+lift,r)) continue;
        if (b.kind!=Rat && wall(p+up(1.3f),q+up(1.3f)+d*r)) continue;
        if (b.kind==Coat && (light(q+up(1)) || seen(q+up(1)))) continue;
        b.p=q;
        turn(b,d,.24f);
        return true;
    }
    return false;
}

void cloth(Beast& b,float stride) {
    for (int j=0;j<2;++j) {
        const float beat=sinf(b.phase*2*pi+j*pi);
        b.skirt[j].pull(b.hem[j],stride*(.14f*beat-.14f)+.023f*sinf(b.age*2+j));
        b.sleeve[j].pull(b.cuff[j],-.085f*beat*stride+.034f*sinf(b.age*3+j));
    }
}
void coat(Beast& b) {
    const V d=flat(s.her-b.p), chest=b.p+up(1);
    const float dist=len(d);
    const bool watched=seen(chest), lit=light(chest);
    if (b.mode==Waiting) {
        b.play(Stand,b.age);
        if (dist<4 || watched) b.noticed=true;
        if (b.noticed && !watched && !lit && dot(front(s.w.yaw),d)>0) b.set(Lifting);
        return;
    }
    if (b.mode==Falling || b.mode==Heap) {
        if (b.mode==Falling) b.play(Fall,b.ticks*dt);
        b.roll=sat(b.roll+dt*.56f);
        b.folded=b.mode==Heap?1.f:ease(b.ticks/17.f);
        if (b.mode==Falling && b.ticks>=18) { b.set(Heap); event("bt_button",b.p); }
        if (b.mode==Heap && b.ticks>240 && !b.revived && !lit && !charge::rack().lit(b.p) && !watched && dist>2) {
            b.revived=true;
            b.hp=6;
            b.set(Lifting);
        }
        return;
    }
    if (lit) {
        if (b.mode==Warning) b.set(Hunting);
        return;
    }
    if (b.mode==Lifting) {
        if (watched) return;
        b.play(Unfold,b.ticks*dt*(b.hung>0?1.72f:1.f));
        b.hung=std::max(0.f,b.hung-.1f);
        b.folded=std::max(0.f,b.folded-.06f);
        if (b.hung<=0 && b.folded<=0) b.set(Hunting);
        return;
    }
    if (b.stun) {
        b.play(Stagger,(12-b.stun)*dt*.84f);
        --b.stun;
        return;
    }
    const bool can=dist<=1.1f && fabsf(s.her.y-b.p.y)<1.1f && !wall(chest,s.her+up(1));
    if (b.mode==Warning) {
        b.play(Reach,b.ticks*dt*.93f);
        if (b.ticks==25 && can) harm(b,120,.76f);
        if (b.ticks>=44) { b.set(Hunting); b.cooldown=33; }
        cloth(b,0);
        return;
    }
    if (watched) return;
    if (can && !b.cooldown) {
        turn(b,d,pi);
        b.set(Warning);
        event("bt_sleeve",b.p);
        return;
    }
    const bool moved=dist>.84f && walk(b,d,.037f,.23f,.32f);
    if (moved) {
        b.phase+=dt;
        b.play(Walk,b.phase*1.11f);
        if (int(b.phase*2)!=int((b.phase-dt)*2)) event("bt_step",b.p);
    } else b.play(Stand,b.age*.36f);
    cloth(b,moved?1.f:0.f);
}
// All mouths in a wave share one bite clock. Only the leading pair
// rush straight in. The rest curl round her boots on either side.
void rat(Beast& b) {
    const V to=flat(s.her-b.p), chest=b.p+up(.06f);
    const float distance=len(to), height=s.her.y-b.p.y;
    const bool safe=height>=.35f;
    if (b.mode==Heap) {
        b.opening=std::max(0.f,b.opening-.14f);
        if (!b.opening) b.set(Gone);
        return;
    }
    if (b.mode!=Rest) {
        b.safe=safe?b.safe+1:0;
        b.chase=s.running?b.chase+1:std::max(0,b.chase-1);
        if (b.safe>=270 || b.chase>=420 || b.age>=21 || lamp(chest) ||
            charge::rack().lit(b.p) || ((s.clock+b.id)%5==0 && at(h.lit,chest))) b.set(Rest);
    }
    if (b.mode==Rest) {
        b.sniff=b.pitch=0;
        if (b.roll>0) {
            b.roll=std::max(0.f,1-b.ticks/9.f);
            b.pitch=.146f*sinf(pi*b.roll);
            return;
        }
        if (!b.trail) { b.set(Heap); return; }
        b.trail=std::max(0,b.trail-2);
        const V q=paths[b.id][b.trail];
        if (!charge::rack().lit(b.p) && charge::rack().lit(q)) { b.set(Heap); return; }
        turn(b,q-b.p,.63f);
        b.p=q;
        b.phase+=3.3f;
        return;
    }
    if (b.mode==Waiting) {
        if (b.ticks<b.delay) return;
        b.set(Hunting);
        if (!b.delay && !(b.id%3)) event("sg_scrabble",b.p);
    }
    b.opening=sat(b.opening+.2f);
    if (safe && b.mode==Warning) b.set(Hunting);
    if (b.mode==Hunting && distance<.83f && !b.cooldown && !safe && !s.bite) b.set(Warning);
    const bool leap=b.mode==Warning;
    V d=unit(to);
    if (!leap) {
        const V u=side(d);
        if (distance>1.55f) {
            // Sample a verge once in six ticks. The stream stays together
            // between wall probes, with a little room for a second file.
            if ((s.clock+b.id)%6==0) {
                b.flank=0;
                for (float sign:{1.f,-1.f}) {
                    const V probe=chest+u*(sign*.82f);
                    if (wall(chest,probe) || ground(probe)<b.p.y-.19f) {
                        b.flank=sign*(.35f+.06f*(b.id%3));
                        break;
                    }
                }
            }
            d=d+u*(b.flank+.15f*sinf(1.3f*b.age+b.id*2.4f));
        } else {
            const float space=safe?.84f:.44f+.077f*(b.id%5);
            d=d*std::clamp((distance-space)*3.f,-1.f,1.f)+u*(b.id%3?.74f:-.74f);
        }
        for (int i=0;i<s.count;++i) {
            const auto& near=s.list[i];
            if (near.kind!=Rat || near.id==b.id || near.mode!=Hunting) continue;
            const V gap=flat(b.p-near.p);
            const float r2=dot(gap,gap);
            if (r2<.09f) d=d+gap*(9.f-100*r2);
        }
    }
    const V old=b.p;
    const float speed=leap?.087f:.057f+.004f*(b.id%5);
    if (walk(b,d,speed,.061f,.095f)) {
        if (b.trail<660) paths[b.id][b.trail++]=old;
        b.phase+=speed*34;
    }
    b.pitch=leap?.20f*sinf(b.ticks*pi/11):0;
    if (leap && !s.bite && b.ticks>=7 && len(flat(s.her-b.p))<.34f &&
        fabsf(s.her.y-b.p.y)<.35f && !wall(chest,s.her+up(.12f))) {
        harm(b,10,0);
        s.bite=15;
        b.cooldown=48+b.id%17;
        b.set(Hunting);
    }
    if (b.mode==Warning && (s.bite || b.ticks>=11)) { b.cooldown=9; b.set(Hunting); }
}
void brolly(Beast& b) {
    const V chest=s.her+up(1.25f);
    if (b.mode==Waiting) {
        if (!b.cooldown && b.ticks>=15+7*(b.n%9) && len(chest-b.p)<19 && !wall(b.p,chest)) {
            b.set(Warning);
            event("bt_clap",b.p);
        }
        return;
    }
    if (b.mode==Warning) {
        b.opening=ease(b.ticks/6.f);
        if (b.ticks>=15) {
            b.target=chest;
            turn(b,chest-b.p,pi);
            b.set(Hunting);
        }
        return;
    }
    if (b.mode==Falling) {
        b.opening=std::max(0.f,b.opening-.12f);
        const V q=b.p-up(.012f*b.ticks);
        if (q.y<=ground(b.p)+.83f || wall(b.p,q) || b.ticks>60) b.set(Gone);
        else b.p=q;
        return;
    }
    const float flight=std::max(26.f,len(b.target-b.home)*4.2f);
    if (b.mode==Hunting) {
        const float t=sat(b.ticks/flight);
        V q=mix(b.home,b.target,t*t);
        q=q+side(front(b.yaw))*(sinf(pi*t)*((b.n&1)?1.f:-1.f));
        b.pitch=-.52f*sinf(pi*t);
        if (!clear(b.p,q,.31f) || q.y<ground(b.p)+.83f) { b.set(Rest); return; }
        b.p=q;
        if (len(b.p-chest)<.67f && !wall(b.p,chest)) {
            harm(b,60,.2f);
            b.set(Rest);
        } else if (t>=1) b.set(Rest);
    } else {
        b.opening=std::max(0.f,b.opening-.085f);
        b.pitch*=.88f;
        const V d=b.home-b.p;
        if (len(d)<.13f) {
            if (!wall(b.p,b.home)) b.p=b.home;
            b.set(Waiting); b.cooldown=65;
        } else {
            const V q=b.p+unit(d)*.115f;
            if (!wall(b.p,q)) b.p=q;
            else if (b.ticks>120) b.set(Gone);
        }
    }
}
#include "beasts_fish.inl"
#include "beasts_inspector.inl"
bool active(const Beast& b) {
    return !(b.kind==Rat && b.mode==Rest) && (b.kind!=Fish || b.swimming) && b.mode!=Gone && b.mode!=Falling && b.mode!=Heap;
}
void tick() {
    s.nearHer=false;
    if (!s.clock) for (V& p:s.track) p=s.her;
    ++s.clock;
    s.track[s.clock%32]=s.her;
    if (s.heard) --s.heard;
    if (s.bite) --s.bite;
    s.running=s.clock>1 && len(flat(s.her-s.lastHer))>.069f;
    for (int i=0;i<s.count;++i) {
        Beast& b=s.list[i];
        if (b.mode==Gone) continue;
        if (h.quiet) {
            if (s.finale && b.kind==Inspector && h.five) s.done=true;
            continue;
        }
        b.age+=dt;
        ++b.ticks;
        if (b.kind==Inspector) {
            const float move=b.mode==Hunting && b.act==Stride?1.f:0.f;
            const float inertia=.28f*(move-b.previousSpeed);
            b.previousSpeed=move;
            for (int j=0;j<16;++j) {
                const float sway=move*.084f*sinf(3.96f*b.phase-.37f*j);
                b.fringe[j].pull(b.lag[j],sway+inertia-.036f*b.hem[j%2]);
            }
        }
        if (b.cooldown) --b.cooldown;
        switch (b.kind) {
        case Brolly: brolly(b); break;
        case Inspector: inspector(b); break;
        case Fish: fish(b); break;
        case Rat: rat(b); break;
        case Coat: coat(b); break;
        default: break;
        }
        if (active(b) && b.mode!=Waiting && len(s.her-b.p)<9) s.nearHer=true;
    }
    s.lastHer=s.her;
}
Body shape(const Beast& b) {
    Body q{b.kind,b.n,{b.p.x,b.p.y,b.p.z},.31f,1.84f,b.mode!=Waiting};
    if (seated(b)) {
        const V p=b.p+seat(b.yaw,b.folded);
        q.p[0]=p.x; q.p[1]=p.y; q.p[2]=p.z;
        q.height-=1.58f*b.folded;
        q.solid=false;
    }
    if (b.kind==Inspector) {
        q.radius=.59f; q.height=b.mode==Rest || b.mode==Offer?2.2f:3.5f;
        q.solid=s.finale && s.round<3;
    }
    if (b.kind==Fish) {
        q.radius=.31f; q.height=.58f; q.p[1]-=.29f; q.solid=false;
    }
    if (b.kind==Brolly) {
        q.radius=.11f+.5f*b.opening; q.height=.87f; q.p[1]-=.82f; q.solid=false;
    }
    if (b.kind==Rat) { q.radius=.128f; q.height=.134f; q.p[1]+=b.pitch; q.solid=false; }
    return q;
}
// Ray against an upright cylinder, including both end caps.
float trace(V a,V d,const Body& q) {
    const V v=a-read(q.p);
    const float aa=dot(flat(d),flat(d)), bb=dot(flat(v),d), cc=dot(flat(v),v)-q.radius*q.radius;
    const float det=bb*bb-aa*cc;
    if (det<0 || (aa<1e-8f && cc>0)) return 1e8f;
    float lo=0,hi=1e8f;
    if (aa>=1e-8f) {
        lo=std::max(lo,(-bb-sqrtf(det))/aa);
        hi=(-bb+sqrtf(det))/aa;
    }
    if (fabsf(d.y)<1e-5f) {
        if (v.y<0 || v.y>q.height) return 1e8f;
    } else {
        float l=-v.y/d.y, u=(q.height-v.y)/d.y;
        if (u<l) std::swap(l,u);
        lo=std::max(lo,l); hi=std::min(hi,u);
    }
    return lo<=hi?lo:1e8f;
}
}

void hang(Picture& out,V hook) {
    for (int i=0;i<roost && out.count<maxDraw;++i) {
        auto& p=out.pose[out.count++];
        p=Pose{};
        p.extra=Folded;
        p.yaw=i*1.742f;
        p.p=hook+V{(i%12-5.5f)*.49f+.11f*sinf(i*2.41f),
                   -.11f-.18f*sinf(i*1.36f),-.47f-(i/12)*.68f+.21f*cosf(i*3.6f)};
    }
}
void hooks(const Hooks& opt) { h=opt; }
void enter(int room,const char* name) {
    s=Scene{};
    s.room=room;
    s.section=section(name);
    s.bench=name && !strcmp(name,"kc_halt");
    s.finale=name && !strcmp(name,"kc_throat");
    publish();
}
void leave() { enter(-1,nullptr); }
void wake(Kind k,int n,const float p[3],float yaw,int group) {
    if (k>=kKinds || s.room<0 || !p || n<0 || !std::isfinite(yaw+len(read(p)))) return;
    int count=0;
    for (int i=0;i<s.count;++i) if (s.list[i].kind==k && s.list[i].mode!=Gone) {
        ++count;
        if (s.list[i].n==n) return;
    }
    if (k==Inspector && (count || s.done || (!s.finale && (glimpsed&(1u<<s.section))))) return;
    if ((k==Brolly && count>=9) || (k==Fish && count)) return;
    const int pack=k==Rat?std::min(14-count,group>0?group:5+(n%8*5+2)%8):1;
    for (int j=0;j<pack;++j) {
        int i=0;
        while (i<s.count && s.list[i].mode!=Gone) ++i;
        if (i==limit) return;
        if (i==s.count) ++s.count;
        Beast& b=s.list[i];
        b=Beast{};
        b.kind=k; b.n=n; b.id=i;
        b.home=b.p=read(p); b.yaw=yaw;
        if (k==Inspector) {
            b.hp=12; b.act=Loom;
            if (s.finale) b.set(Hunting);
        }
        if (k==Coat) {
            b.hp=6+n%3;
            if (s.bench) b.folded=1;
            else b.hung=1;
        }
        if (k==Rat) { b.hp=1; b.delay=3*j+count%5; }
        if (k==Brolly) { b.hp=2; if (!s.roof) { s.hook=b.p; s.roof=true; } }
        if (k==Fish) b.hp=3;
    }
}
void calm(Kind k) {
    for (int i=0;i<s.count;++i) if (s.list[i].kind==k) s.list[i].set(Gone);
    publish();
}
void step(const World& w) {
    if (w.room!=s.room || s.room<0 || !std::isfinite(w.dt+w.yaw+len(read(w.her)))) return;
    s.w=w;
    s.her=read(w.her);
    s.eye=s.her+up(1.55f);
    s.spare+=std::clamp(w.dt,0.f,.25f);
    while (s.spare>=dt-.000001f) { s.spare-=dt; tick(); }
    publish();
}
int alive() {
    int n=0;
    for (int i=0;i<s.count;++i) if (active(s.list[i])) ++n;
    return n;
}
int bodies(Body* out,int most) {
    int n=0;
    for (int i=0;i<s.count && n<most;++i) if (active(s.list[i])) out[n++]=shape(s.list[i]);
    return n;
}
bool hit(const float from[3],const float dir[3],float reach,int damage) {
    if (h.quiet || !from || !dir || damage<=0 || !(reach>0)) return false;
    const V a=read(from),d=unit(read(dir));
    if (!std::isfinite(len(a)+len(d)) || len(d)<.9f) return false;
    noise(from);
    Beast* best=nullptr;
    for (int i=0;i<s.count;++i) {
        Beast& b=s.list[i];
        if (!active(b) || (b.kind==Inspector && (!s.finale || b.mode==Rest || b.mode==Offer))) continue;
        float t=trace(a,d,shape(b));
        if (b.kind==Fish) for (int j=1;j<24;++j) {
            const V p=b.spine[j];
            const float r=.29f-.18f*(j/23.f)*(j/23.f);
            t=std::min(t,trace(a,d,{Fish,b.n,{p.x,p.y-r,p.z},r,2*r,false}));
        }
        if (t<=reach && t<1e8f && !wall(a,a+d*t)) { best=&b; reach=t; }
    }
    if (!best) return false;
    Beast& b=*best;
    if (b.kind==Inspector) {
        const V point=a+d*reach-b.p;
        const bool hollow=b.glow>0 && fabsf(point.y-2.22f)<.41f &&
                          fabsf(dot(side(front(b.yaw)),point))<.29f;
        b.gape=sat(b.gape+.115f*damage);
        b.hp-=std::min(12,damage)*(hollow?3:1);
        if (b.hp<=0) {
            b.hp=12;
            b.stun=23;
            b.set(Hunting);
            event("bt_stagger",b.p);
        }
        return true;
    }
    if (b.kind==Fish) {
        if (--b.hp==0) release(b);
        return true;
    }
    if (b.kind==Rat) { b.set(Gone); return true; }
    if (b.kind==Brolly) {
        if (--b.hp==0) { b.set(Falling); event("bt_snap",b.p); }
        return true;
    }
    b.stun=12;
    if ((b.hp-=damage)<=0) { b.set(Falling); b.roll=0; b.hung=0; }
    else if (!seated(b)) { b.hung=0; b.set(Hunting); }
    return true;
}
void signal(const float at_[3]) {
    if (h.quiet || s.room<0) return;
    const V p=read(at_);
    bool squeak=false, snap=false;
    for (int i=0;i<s.count;++i) {
        auto& b=s.list[i];
        if (!active(b)) continue;
        const float d=len(p-b.p);
        if (b.kind==Rat && d<=6 && b.mode!=Rest) {
            b.set(Rest);
            b.roll=1;
            if (!squeak) event("sg_squeak",b.p);
            squeak=true;
        } else if (b.kind==Coat && d<=4) {
            b.hung=b.roll=0;
            b.stun=0;
            b.set(Falling);
        } else if (b.kind==Brolly && d<=5) {
            b.set(Falling);
            if (!snap) event("bt_snap",b.p);
            snap=true;
        } else if (b.kind==Fish) {
            // Even the very end of the tail feels it at the surface.
            for (V q:b.spine) {
                q.y=b.level;
                if (len(q-p)>8 && len(p-b.p)>8) continue;
                release(b);
                b.shy=300;
                b.target=p;
                break;
            }
        } else if (b.kind==Inspector && s.finale && s.round<3 && b.shield!=s.round &&
                   (b.mode==Hunting || b.mode==Warning)) {
            b.shield=s.round;
            b.shy=90;
            b.set(Hunting);
        }
    }
}
void noise(const float* at_) {
    if (!at_ || !std::isfinite(len(read(at_)))) return;
    s.sound=read(at_);
    s.heard=126;
}
bool held(float jaw[3]) {
    if (h.quiet) return false;
    for (int i=0;i<s.count;++i) {
        const Beast& b=s.list[i];
        if (b.kind!=Fish || b.mode!=Warning) continue;
        jaw[0]=b.p.x; jaw[1]=b.p.y; jaw[2]=b.p.z;
        return true;
    }
    return false;
}
int rounds() { return s.round; }
bool finished() { return s.done; }
bool facing() { return s.nearHer; }
void picture(Picture& out) {
    std::lock_guard<std::mutex> lock(gate);
    out.room=shared.room;
    out.count=shared.count;
    std::copy_n(shared.pose,out.count,out.pose);
}
#ifdef BEAST_VIEW
void preview(const Picture& in) { shared=in; }
#endif
}
