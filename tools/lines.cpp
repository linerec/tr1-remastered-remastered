// lines city.trc    Offline, in an empty working directory. Read with lines_map.py.
// Feet at both ends, including while hanging. City units, seconds, y up.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>
#include "../src/city_data.h"
#include "../src/city_climb.h"
#include "../src/city_physics.h"
#if __has_include("her_sim.h")
#include "her_sim.h"
#define LINES_SIM
#endif
using namespace trmod;
namespace trmod { void log(const char*, ...) {} }
namespace trmod { namespace city {
File town;
const void* section(const char* key, size_t& n) { return town.get<unsigned char>(key,n); }
} }
namespace {
namespace ph = cityphys;
namespace cl = city::climb;
using P = cl::Point;
using city::town;
using city::section;
const int16_t* heights;
const auto start = std::chrono::steady_clock::now();
double seconds() { return std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count(); }
constexpr float metre=434, reach=870;
#ifdef LINES_SIM
constexpr float run=her::run*30, launch=-her::launch, gravity=her::gravity;
#else
constexpr float run=47*30, launch=104, gravity=6;
#endif
enum Place { Street, Top, Lip, Pole, Cable, Canvas, Board, Rail, Soft, Ride, Gust };
enum Move { Run, Hurdle, Step, Pull, Wall, Leap, Dash, Drop, Release, Climb, Line, Spring, Balance,
            Hang, Swing, Slide, Lift, Belt, Cushion, Wind, Tilt, Spin, Break, Way };
struct Site { P p; float base; int kind, owner; float throwY; };
struct Edge { int a,b; float time, rise; int move; };
struct Miss { int a,b; float span, shortBy; };
struct Toy {
    char name[20]; uint16_t kind, flags; unsigned first,count;
    int prop,props,link; float hour[2],v[10]; unsigned pad;
};
struct Pt { P p; float w; };
struct Prism { unsigned first,count; float low,high; };
struct WallRow { float a[2], b[2], half, low, high; unsigned matter; };
static_assert(sizeof(Toy)==96 && sizeof(Site)==28 && sizeof(Edge)==20, "line records");
std::vector<Site> sites;
std::vector<Edge> edges;
std::vector<Miss> misses;
constexpr int side=256;
std::vector<int> grid[side*side];
float sq(float x) { return x*x; }
float flat(P a,P b) { return sqrtf(sq(b.x-a.x)+sq(b.z-a.z)); }
P lerp(P a,P b,float t) { return {a.x+t*(b.x-a.x),a.y+t*(b.y-a.y),a.z+t*(b.z-a.z)}; }
int bin(float x) { return std::clamp(int(x/2048),0,side-1); }
template<class F> void near(P p,float r,F f) {
    for(int x=bin(p.x-r);x<=bin(p.x+r);++x) for(int z=bin(p.z-r);z<=bin(p.z+r);++z)
        for(int i:grid[x*side+z]) if(sq(sites[i].p.x-p.x)+sq(sites[i].p.z-p.z)<=r*r) f(i);
}
float land(P p) {
    const int n=town.size*2+1;
    return float(heights[std::clamp(int(p.x/512+.5f),0,n-1)*n+std::clamp(int(p.z/512+.5f),0,n-1)]);
}
bool clear(P a,P b,float y) {
    const float u[]={a.x,a.y+y,a.z},v[]={b.x,b.y+y,b.z};
    return !ph::ray(u,v,ph::SEE_FIXED).hit;
}
int add(P p,int k,int owner,float boost=0) {
    if(p.x<0||p.z<0||p.x>=town.size*1024||p.z>=town.size*1024) return -1;
    int id=-1;
    near(p,k<=Top?245.f:40.f,[&](int i){
        auto& s=sites[i];
        if(k==s.kind && fabsf(s.p.y-p.y)<55 && (k<=Top||owner==s.owner)) id=i;
    });
    if(id>=0) return id;
    id=int(sites.size());
    sites.push_back({p,land(p),k,owner,boost});
    grid[bin(p.x)*side+bin(p.z)].push_back(id);
    return id;
}
int floorAt(float x,float z,float ceiling=90000) {
    auto u=ph::under(x,ceiling,z,0,1);
    const P p{x,u.y,z};
    if(u.kind==ph::GROUND && u.matter==ph::WATER && u.y<0) return -1;
    if(u.kind==ph::PROP) {
        const int skip=-1;
        const auto solid=ph::over(x,p.y,z,1,1,&skip,0);
        if(solid.kind==ph::NOTHING||fabsf(solid.y-p.y)>3) return -1;
    }
    if(!ph::space(x,p.y+2,z,760,100)) return -1;
    int owner=u.kind==ph::BUILDING?u.index:u.kind==ph::PROP?-2-u.index:-1;
    return add(p,(u.kind==ph::GROUND && p.y<land(p)+190)?Street:Top,owner);
}
void join(int i,int j,int k,float t) {
    if(i>=0&&j>=0&&i!=j) edges.push_back({i,j,std::max(.075f,t),sites[j].p.y-sites[i].p.y,k});
}
void surfaces() {
    // Three metre lattice, with both levels under bridges and arches.
    for(float x=651;x<town.size*1024;x+=1302) for(float z=651;z<town.size*1024;z+=1302) {
        int i=floorAt(x,z);
        if(i>=0 && sites[i].p.y-sites[i].base>900) floorAt(x,z,sites[i].base+170);
    }
    size_t n,m;
    auto r=town.get<float>("RING",m);
    auto h=town.get<Prism>("PRSM",n);
    for(size_t i=0;i<n;++i) {
        const auto& q=h[i];
        float x=0,z=0;
        for(unsigned j=0;j<q.count;++j) {
            const float* a=r+2*(q.first+j);
            const float* b=r+2*(q.first+(j+1)%q.count);
            x+=a[0]; z+=a[1];
            float dx=b[0]-a[0],dz=b[1]-a[1],d=sqrtf(dx*dx+dz*dz);
            int steps=int(ceilf(d/1400));
            for(int l=0;l<steps;++l) {
                float t=(l+.5f)/steps;
                floorAt(a[0]+t*dx-185*dz/d,a[1]+t*dz+185*dx/d);
            }
        }
        floorAt(x/q.count,z/q.count);
    }
    auto w=town.get<WallRow>("WALL",n);
    for(size_t j=0;j<n;++j) {
        auto& v=w[j];
        float dx=v.b[0]-v.a[0],dz=v.b[1]-v.a[1],d=sqrtf(dx*dx+dz*dz);
        if(v.half<62 || d<120) continue;
        for(float t=.5f;t<ceilf(d/1500);t+=1)
            floorAt(v.a[0]+dx*t/ceilf(d/1500),v.a[1]+dz*t/ceilf(d/1500),v.high+50);
    }
    auto things=town.get<city::Thing>("THNG",n);
    for(size_t i=0;i<n;++i) {
        const auto& p=things[i].p;
        auto u=ph::under(p[0],p[1]+2400,p[2],0,1);
        if(u.y>p[1]+80 && u.y<=p[1]+2400) floorAt(p[0],p[2],u.y+1);
    }
}
void grips() {
    size_t n;
    auto rows=town.get<cl::Hold>("HOLD",n);
    for(size_t i=0;i<n;++i) {
        const auto& h=rows[i];
        int k=h.kind==cl::Line?Cable:h.kind==cl::Bar?Rail:h.kind==cl::Beam?Board:
              h.kind==cl::Awning?Canvas:h.kind==cl::Ledge?Lip:Pole;
        P a=h.a,b=h.b;
        float nx=h.nx,nz=h.nz;
        if(k==Cable) {
            float d=std::max(1.f,flat(a,b)); nx=(a.x-b.x)/d; nz=(a.z-b.z)/d;
        }
        if(k==Canvas||k==Rail) a=b=lerp(a,b,.5f);
        if(k==Lip) {
            P p=lerp(a,b,.5f);
            if(h.flags&cl::Top) floorAt(p.x-192*nx,p.z-192*nz);
            a=lerp(h.a,h.b,.1f); b=lerp(h.a,h.b,.9f);
        }
        if(k==Pole||k==Lip||k==Cable||k==Rail) {
            if(k==Pole) {
                float y=ph::ground(a.x+150*nx,land(a)+190,a.z+150*nz);
                a.y=std::min(b.y,std::max(a.y,y+reach));
            }
            for(auto p:{&a,&b}) { p->x+=101*nx; p->z+=101*nz; p->y-=reach; }
        }
        const auto put=[&](P p){
            if(!ph::space(p.x,p.y+10,p.z,735,90)) return -1;
            return add(p,k,int(i),k==Canvas?137.f:0);
        };
        int u=put(a),v=put(b);
        if(u<0||v<0||u==v||!clear(a,b,385)) continue;
        if(k==Cable) {
            bool free=true;
            for(float t:{.2f,.4f,.5f,.6f,.8f}) {
                P p=lerp(a,b,t);
                if(!ph::space(p.x,p.y+7,p.z,740,94)) free=false;
            }
            if(!free) continue;
        }
        float len=sqrtf(sq(flat(a,b))+sq(b.y-a.y));
        int mode=k==Pole?Climb:k==Cable?Line:k==Board?Balance:Hang;
        float t=len/(k==Pole?260:k==Cable?1980:k==Board?1100:270);
        join(u,v,mode,t);
        if(k!=Cable) join(v,u,mode,k==Pole?len/run:t);
    }
}
void machines() {
    size_t n,m;
    auto rows=town.get<Toy>("TOYS",n); auto pts=town.get<Pt>("TPTS",m);
    for(size_t i=0;i<n;++i) {
        const auto& t=rows[i]; const auto k=t.kind;
        if(!pts||t.count<2||t.first>m||t.count>m-t.first||k>11||k==10) continue;
        auto q=pts+t.first;
        if(k==1||k==7||k==9) {
            P p=q[0].p;
            for(unsigned j=1;j<t.count;++j) p=lerp(p,q[j].p,1.f/(j+1));
            if(k==7) p.y=std::max(q[0].p.y,q[1].p.y);
            int u=add(p,k==1?Canvas:k==7?Soft:Ride,-int(i)-2,sqrtf(12*metre*std::max(0.f,t.v[1])));
            if(k==9) {
                int v=floorAt(p.x,p.z,p.y-130);
                if(v>=0 && sites[v].p.y<p.y-130)
                    join(u,v,Break,t.v[0]+sqrtf((p.y-sites[v].p.y)/2700));
            }
            continue;
        }
        if(k==3) { P p=q[1].p; p.y-=reach; add(p,Rail,-int(i)-2); continue; }
        if(k==8) {
            P a=lerp(q[0].p,q[1].p,.5f),b=a;
            a.y=std::min(q[0].p.y,q[1].p.y); b.y=a.y+t.v[1]*metre;
            join(add(a,Gust,int(i)),add(b,Gust,int(i)),Wind,t.v[1]/4); continue;
        }
        int last=-1;
        for(unsigned j=0;j<t.count;++j) {
            int u=add(q[j].p,Ride,int(i));
            if(j) {
                const int mode[]={Slide,Spring,Lift,Swing,Tilt,Spin,Belt,Cushion,Wind,Break,Run,Way};
                float speed=k==0?t.v[1]:k==6?fabsf(t.v[0]):3.f;
                float time=k==2?q[j].w-q[j-1].w:flat(q[j].p,q[j-1].p)/(metre*std::max(1.f,speed));
                join(last,u,mode[k],time);
                if((k==2&&!t.v[4])||k==4||k==5||k==11) join(u,last,mode[k],time);
            }
            if(k==4 && u>=0) sites[u].throwY=sqrtf(12*metre*std::max(0.f,t.v[3]));
            last=u;
        }
    }
}
bool hand(int k) { return k==Pole||k==Lip||k==Cable||k==Rail; }
// -104 at launch, gravity before displacement. Keep the quoted flat
// distances as budgets, scaling by the usable part of the descending arc.
float ticks(float v,float dy) {
    float a=v-gravity*.5f,d=a*a-2*gravity*dy;
    return d>=0?(a+sqrtf(d))/gravity:0;
}
bool air(P a,P b,float t) {
    P p=lerp(a,b,.5f);
    p.y+=.75f*t*t;
    return clear(a,p,115)&&clear(p,b,115)&&clear(a,p,735)&&clear(p,b,735);
}
bool carries(P p,float tolerance) {
    const auto u=ph::under(p.x,p.y,p.z,tolerance,12);
    return fabsf(u.y-p.y)<tolerance && !(u.kind==ph::GROUND&&u.matter==ph::WATER&&u.y<0);
}
void connect(int i,int j,float d) {
    const Site &s=sites[i],&r=sites[j];
    P a=s.p,b=r.p,m=lerp(a,b,.5f);
    float y=b.y-a.y,h=fabsf(y);
    auto both=[&](int k,float t){ join(i,j,k,t); join(j,i,k,t); };
    // The deck above a platform is not a hole in it.
    if((s.kind==Board||r.kind==Board)&&d<200&&h>195) return;
    if(hand(s.kind)&&hand(r.kind)&&s.kind==r.kind&&s.owner==r.owner) return;
    if(s.kind==Pole&&r.kind==Pole&&d<130&&h<=220) {
        if(clear(a,b,380)) both(Climb,h/260);
        return;
    }
    if(s.kind==Lip&&r.kind==Lip&&d<520&&h<=110) {
        if(clear(a,b,380)) both(Hang,d/270);
        return;
    }
    bool stand=!hand(s.kind)&&!hand(r.kind)&&s.kind!=Canvas&&r.kind!=Canvas;
    if(stand&&h<=.45f*metre && d<=2070 && carries(m,195)) {
        if(clear(a,b,210)&&clear(a,b,710)) {
            if(s.kind==Board||r.kind==Board) both(Balance,d/1090);
            else both(h>80?Step:Run,d/run);
            return;
        }
    }
    if(stand && h<185 && d<=1730 && d>650) {
        // A fence is a hurdle only if its top is low and narrow enough.
        const float u[]={a.x,a.y+185,a.z},v[]={b.x,b.y+185,b.z};
        auto hit=ph::ray(u,v,ph::SEE_FIXED);
        if(hit.hit) {
            auto top=ph::under(hit.at[0],a.y+501,hit.at[2],0,18);
            auto back=ph::ray(v,u,ph::SEE_FIXED);
            if(top.y-a.y>=195 && top.y-a.y<=500 && back.hit && d*(1-back.t-hit.t)<=565 &&
               clear(a,b,515)&&clear(a,b,990)) { both(Hurdle,d/run+.18f); return; }
        }
    }
    auto move=[&](int from,int to){
        auto &u=sites[from],&v=sites[to];
        P p=u.p,q=v.p;
        float dy=q.y-p.y;
        if(d<660 && dy>190 && dy<=1390 && !hand(v.kind) && u.kind!=Canvas) {
            P high=p; high.y=q.y;
            if(clear(p,high,400)&&clear(high,q,155)&&clear(high,q,735)) {
                int k=dy<=499?Step:dy<=868||hand(u.kind)?Pull:Wall;
                if(!hand(u.kind)||dy<=1045) { join(from,to,k,d/run+dy/1140+.08f); return; }
            }
        }
        if(d<470 && h<=220 && (hand(v.kind)||hand(u.kind))) {
            if(clear(p,q,380)) join(from,to,hand(v.kind)?Hang:Release,.28f+d/run);
            return;
        }
        bool spring=u.kind==Canvas||(u.kind==Ride && u.throwY>0 && dy>195);
        float speed=spring?u.throwY:hand(u.kind)?76.f:launch;
        float t=ticks(speed,dy);
        if(!t) return;
        float range=hand(u.kind)?64*t:5.2f*metre*t/ticks(launch,0);
        if(d>range) {
            if(u.kind==Top&&v.kind==Top&&h<1500&&d-range<1760&&u.owner!=v.owner&&
               !carries(m,300)&&clear(p,q,h+190)) misses.push_back({from,to,d,d-range});
            return;
        }
        if(!air(p,q,t)) return;
        int k=spring?(u.kind==Ride?Tilt:Spring):v.kind==Soft?Cushion:u.kind==Rail?Swing:hand(u.kind)?Release:
              dy<-500&&d<1550?Drop:hand(v.kind)?Hang:d<=3.3f*metre*t/ticks(launch,0)?Leap:Dash;
        join(from,to,k,t/30+(spring?.133f:.06f));
    };
    move(i,j); move(j,i);
}
void paths() {
    for(int i=0;i<int(sites.size());++i) {
        const Site& a=sites[i];
        // Prefer local footholds. Retain separate candidates for a different
        // level, a grip, the opposite bank of a gap and a longer falling jump.
        int next[8*6]={}; float dist[8*6]={};
        near(a.p,a.kind==Street?2450.f:4350.f,[&](int j){
            if(i==j) return;
            auto& b=sites[j];
            if(b.kind!=Street && (a.kind==Street||j<i)) return;
            if(b.kind==Street && a.kind==Street && j<i) return;
            float dx=b.p.x-a.p.x,dz=b.p.z-a.p.z,d=flat(a.p,b.p),h=fabsf(b.p.y-a.p.y);
            if(h>13000 && a.kind!=Canvas && b.kind!=Canvas) return;
            if(a.kind==Street&&b.kind==Street && (d>2070||h>870)) return;
            if(d>2260 && h<200 && (a.kind!=Top||b.kind!=Top||a.owner==b.owner)) return;
            int dir=fabsf(dx)*2.414f<fabsf(dz)?(dz<0?6:2):fabsf(dz)*2.414f<fabsf(dx)?(dx<0?4:0):
                    dx<0?(dz<0?5:3):(dz<0?7:1);
            int slot=dir+8*(d>2260?5:hand(b.kind)?4:b.kind>=Canvas?3:h>800?2:h>195?1:0);
            float cost=d+.22f*h;
            if(!next[slot]||cost<dist[slot]) { next[slot]=j+1; dist[slot]=cost; }
        });
        for(int v:next) if(v) connect(i,v-1,flat(a.p,sites[v-1].p));
        if(i%4096==0 && seconds()>85) { puts("physics budget exhausted"); exit(2); }
    }
}
void output(const char* name,const void* p,size_t n) {
    FILE* f=fopen(name,"wb");
    if(!f||fwrite(p,1,n,f)!=n||fclose(f)) { perror(name); exit(1); }
}
}
int wmain(int argc,wchar_t** argv) {
    std::string why;
    if(argc!=2||!town.load(argv[1],why)||!ph::load(&section,why)) { puts(why.c_str()); return 1; }
    size_t n;
    heights=town.get<int16_t>("HGHT",n);
    surfaces(); printf("%.2fs %zu surfaces\n",seconds(),sites.size());
    grips(); machines(); printf("%.2fs %zu sites\n",seconds(),sites.size());
    paths();
    ph::close();
    const void* w=section("WPNT",n); output("walks.bin",w,n);
    w=section("WPLC",n); output("places.bin",w,n);
    w=section("HOLD",n); output("holds.bin",w,n);
    output("sites.bin",sites.data(),sites.size()*sizeof(Site));
    output("edges.bin",edges.data(),edges.size()*sizeof(Edge));
    output("misses.bin",misses.data(),misses.size()*sizeof(Miss));
    printf("%.2fs %zu moves, %zu short flights\n",seconds(),edges.size(),misses.size());
    return 0;
}
