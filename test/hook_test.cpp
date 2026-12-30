#include "../src/hook_core.h"
#include "../src/hook_trigger.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <chrono>
using namespace trmod::hook;
static int allocs;
void* operator new(size_t n) {
    ++allocs;
    if (void* p=malloc(n)) return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { free(p); }
void operator delete(void* p,size_t) noexcept { free(p); }
static unsigned seed=3064;
float roll(float a,float b) {
    seed=seed*1664525+1013904223;
    return a+(b-a)*(seed>>8)*(1.f/16777216);
}

// A building occupies the positive x,z quadrant. The opposite side of
// the street is a wall. In rooms there is a ceiling as well.
struct Street {
    float back=-4000, ground=4500, ceiling=-3000;
    Edge intended{};
    Hit ray(V a,V b) const {
        float t=2;
        V normal;
        auto plane=[&](float x,float y,V n,float u,float v) {
            if (x<=0 && y>0) {
                float s=x/(x-y);
                if (s<t && u+(v-u)*s>0) { t=s; normal=n; }
            }
        };
        plane(a.x,b.x,{-1,0,0},a.z,b.z);
        plane(a.z,b.z,{0,0,-1},a.x,b.x);
        plane(back-a.x,back-b.x,{1,0,0},1,1);
        plane(a.y-ground,b.y-ground,{0,-1,0},1,1);
        plane(ceiling-a.y,ceiling-b.y,{0,1,0},1,1);
        return {t<=1,mix(a,b,t),normal};
    }
    float floor(V) const { return ground; }
    V solid(V a,V p,float r,V& n) const {
        if (p.x> -r && p.z> -r) {
            if (a.x<=-r) { p.x=-r; n={-1,0,0}; }
            else { p.z=-r; n={0,0,-1}; }
        }
        if (p.x<back+r) { p.x=back+r; n={1,0,0}; }
        if (p.y<ceiling+762) { p.y=ceiling+762; n=down; }
        return p;
    }
    void edges(V,Search& s) const {
        s({{-900,-900,50},{-900,-900,3000},{},0,9});
        s({{250,-200,1000},{260,-200,1500},{},0,10});
        s(intended);
    }
};
void gates() {
    bool doors[1024]={};
    doors[17]=true;
    uint16_t fd[]={2,0,3,0,0x8004,0,1024,0,0x8003};
    assert(decode(fd,doors,false).replay==fd+4);
    assert(decode(fd,doors,true).cut);
    fd[8]=0x8011;
    assert(decode(fd,doors,false).cut);
    for (int act : {3,4,5,6,7,10}) {
        fd[8]=uint16_t(0x8000+(act<<10));
        assert(decode(fd,doors,false).cut);
    }
    fd[8]=0x8003;
    for (int type : {1,2,3,4,5,6,7}) {
        fd[4]=uint16_t(0x8004+(type<<8));
        assert(decode(fd,doors,false).cut);
    }
    static Level grid;
    grid.add(2,-2,-1024,1024,3,nullptr);
    grid.add(1,-2,-1024,1024,3,fd+4);
    auto blocked=[](const Volume& v){return !v.trigger;};
    auto crossed=[](const Volume& v){return v.trigger!=nullptr;};
    V a{-1000,0,-1560},b{3860,0,-1560};
    assert(grid.trace(a,b,blocked) && grid.trace(b,a,blocked));
    assert(grid.trace(a,b,crossed) && !grid.trace(a-down*1190,b-down*1190,blocked));
    assert(!grid.trace(a,mix(a,b,.6f),blocked));
}
void contracts() {
    gates();
    Street w;
    w.ceiling=-30000; w.ground=6000; w.back=-64000;
    V a{-9000,-2200,-3000}, p{-9000,1800,-3000};
    Rope r;
    r.attach(a,p,{105,0,0},22*metre);
    float e=r.energy();
    int crossings=0;
    for (int i=0;i<400;++i) {
        float x=r.hand.x;
        assert(r.step(w,{}));
        if ((x-a.x)*(r.hand.x-a.x)<0) ++crossings;
        assert(fabsf(r.energy()-e)<5);
        assert(fabsf(r.span()-r.length)<1);
    }
    assert(crossings>=4);
    r.attach(a,p,{},22*metre);
    Keys wind{{},4*metre/30};
    for (int i=0;i<30;++i) assert(r.step(w,wind));
    assert(fabsf(p.y-r.hand.y-4*metre)<1);
    Rope climbing=r;
    assert(fabsf(climbing.release().y+4*metre/30*1.1f)<.2f);
    wind.reel*=-1;
    assert(r.step(w,wind) && r.length>r.span()+30);
    assert(sag(w,a,r.hand,r.length-r.span())>0);
    for (int m : {22,30}) {
        Shot b;
        V target=p+V{0,-float(m)*metre,0};
        b.fire(p,down*-1,m*metre,Target{{},target,0});
        int ticks=0;
        do { ++ticks; b.step(w,p,m*metre); } while (b.state==Flight::Out && ticks<=10);
        assert(b.state==Flight::Bite && ticks==(m==22?8:10));
    }
    V axis{0,0,1};
    w.intended={p+axis*3000+V{208,0,0},p+axis*3000+V{208,0,0},{},0,33};
    Search in{p,axis,22*metre,false};
    assert(in.best(w).edge.id==33);
    w.intended.a.x+=6; w.intended.b.x+=6;
    Search outside{p,axis,22*metre,false};
    assert(!outside.best(w));
    w.intended={{500,0,1000},{500,0,1400},{},0,41};
    V origin{-900,0,1000};
    Search blocked{origin,{1,0,0},22*metre,false};
    assert(!blocked.best(w));
    r.attach({-120,-1100,600},{-110,1800,600},{},22*metre);
    r.wall={-1,0,0};
    assert(r.step(w,{{},0,true}) && r.v.x<-80);
}
// A street that climbs and has kerbs, as the town has: wound in along it, her boots stay on it.
struct Road : Street {
    float bank=0, kerb=0;
    float floor(V p) const {
        const float along=p.x+20000;
        return 2000-along*bank-(p.x>-16000 ? kerb : 0)-(p.x>-13000 ? kerb : 0);
    }
    V solid(V a,V p,float,V& n) const {
        if (p.y>floor(p)+1) { n=unit(a-p); return a; }
        return p;
    }
};
void dragged() {
    for (float bank : {0.f,.03f,.08f,.2f,.45f,-.1f}) for (float kerb : {0.f,20.f,52.f,80.f}) for (float speed : {4.f,5.6f}) {
        Road w;
        w.ground=90000; w.ceiling=-90000; w.back=-64000; w.bank=bank; w.kerb=kerb;
        V feet{-20000,0,-3000};
        feet.y=w.floor(feet);
        Rope r;
        V top{-11500,w.floor({-11500,0,0})-3900,-3000};
        r.attach(top,feet-down*reach,{},30*metre);
        for (int i=0;i<330;++i) {
            r.step(w,{{},speed*metre/30});
            const V boots=r.hand+down*reach;
            assert(boots.y<=w.floor(boots)+1.5f);
        }
        assert(r.span()<230);
    }
    // Under a thin ledge nothing pulls her up through it.
    struct Ledge : Street { float floor(V p) const { return p.x>-5000 && p.y>920 ? 1000.f : 6000.f; } } w;
    w.ground=90000; w.ceiling=-90000; w.back=-64000;
    Rope r;
    r.attach({-5000,-2000,-3000},{-7600,1050-reach,-3000},{60,0,0},22*metre);
    float last=r.hand.y;
    for (int i=0;i<60;++i) { r.step(w,{}); assert(fabsf(r.hand.y-last)<120); last=r.hand.y; }
}
int main() {
    auto start=std::chrono::steady_clock::now();
    int base=allocs, bends=0, walls=0, bites=0, misses=0, unwound=0;
    contracts();
    dragged();
    const int cases[][2]={
        {-300,2600},{-280,2800},{-480,2400},{-770,2300},{-360,2500},
        {-610,3100},{-750,2500},{-880,1900},{-240,2100},{-260,1800},
        {-410,2200},{-320,2200},{-440,2800},{-660,3100},{-920,2300},
        {-130,1100},{-190,1130},{-225,1410},{-330,1500},{-415,2000},
        {-1300,3400},{-1200,4100},{-1500,4900},{-1400,5100},{-1600,3300},
        {-2300,3100},{-2100,4100},{-2250,5100},{-2190,6100},{-1900,3600},
        {-1150,5100},{-1100,5010},{-1870,5700},{-1660,4400},{-1950,5100},
        {-3150,6200},{-3300,6400},{-3750,7100},{-3110,6800},{-3500,7110},
        {-650,1710},{-700,1620},{-840,1550},{-800,1770},{-920,2110},
        {-440,5300},{-430,7500},{-410,7900},{-500,8100},{-550,8500}
    };
    for (auto& c:cases) {
        Street w;
        V from{-1800,1300,-500};
        V at{float(c[0]),-450,float(c[1])};
        w.intended={at-V{0,0,180},at+V{0,0,180},{},0,11};
        Search s{from,unit(at-from+V{21,15,0}),22*metre,false};
        assert(s.best(w).edge.id==11);
    }
    for (int i=0;i<10000;++i) {
        Street w;
        w.back=roll(-4500,-2500);
        w.ceiling=i%2 ? -30000.f : -1300.f;
        w.ground=roll(2900,5400);
        V startAt{roll(-2000,-180),roll(1000,2100),roll(100,1700)};
        V anchor{roll(200,1400),-700,roll(-2400,-800)};
        if (w.ray(startAt,anchor).hit) anchor.x=-12;
        Shot shot;
        float range=metre*(i%2?22:30);
        bool miss=i%10==0;
        shot.fire(startAt,unit(V{1,-.1f,.2f}),range,miss?Target{}:Target{{},anchor,0});
        int time=0;
        do { shot.step(w,startAt,range); ++time; } while (shot.state==Flight::Out && time<12);
        assert(time<=10);
        if (miss) {
            ++misses;
            for (int t=0;t<20;++t) shot.step(w,startAt,range);
            assert(shot.state==Flight::Idle);
        } else { assert(shot.state==Flight::Bite); ++bites; }
        Rope r;
        r.attach(anchor,startAt,{roll(-95,120),roll(-70,70),roll(-120,170)},range);
        int turns=int(roll(25,95));
        for (int t=0;t<turns;++t) {
            float e=r.energy();
            Keys k;
            if (i%3==0) {
                k.drive={roll(-1,1),0,roll(-1,1)};
                k.reel=t<20 ? 57.86667f : t<29 ? -58.f : 0;
                k.push=t==20;
            }
            int n=r.n;
            assert(r.step(w,k));
            if (i%3!=0) assert(r.energy()<=e+.05f);
            assert(std::isfinite(r.energy()) && r.span()<=r.length+.2f && r.length<=range);
            assert(r.hand.x<=-radius || r.hand.z<=-radius);
            assert(r.hand.x>=w.back+radius && r.hand.y+reach<=w.ground+.05f && r.hand.y+reach>=w.ceiling+761.9f);
            for (int j=1;j<r.n;++j) assert(!w.ray(r.point[j-1],r.point[j]).hit);
            assert(!w.ray(r.pivot(),r.hand).hit);
            bends+=r.n>n; unwound+=r.n<n; walls+=len(r.wall)>.5f;
        }
        V speed=r.v, out=r.release();
        assert(!r.n && len(out-speed*(speed.y<0?1.1f:1))<.001f);
    }
    assert(bends && walls && unwound && allocs==base);
    double sec=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
    printf("50 sights, %d bites, %d misses, 10000 swings, %d wraps, %d clear, %d wall ticks, %d allocations, %.3fs\n",
        bites,misses,bends,unwound,walls,allocs-base,sec);
}
