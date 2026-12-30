// Two buried rooms in the same cell, their axes a quarter turn apart.
// Actual WORK and USES tables, the control step, climb motion and grapnel flight.
#define NOMINMAX
#include "../src/city_sight.h"
#include "../src/city_wild_detail.h"
#include "../src/city_wild_water.h"
#include "../src/city_climb.h"
#include "../src/city_physics.h"
#include "../src/hook_core.h"
#include <cassert>
#include <chrono>
#include <cstdio>
using namespace trmod;
namespace w = city::wild;
namespace sight = city::sight;
namespace climb = city::climb;
namespace walls = cityphys::walls;
using w::P;
constexpr float M = 434.f;
constexpr P originA{220000,-17000,210000}, originB{220000,-27000,210000};
rooms::House houses[2]{};
float distance(P p,P q) { P d=p-q; return std::hypot(d.x,d.y,d.z); }
float largest=0;
P tick(int room,P p,P d={}) {
    w::Step s=w::step(room,p+d,true);
    assert(!s.cut && !s.reset);
    P next=s.carried ? s.move.point(p+d) : p+d;
    next={roundf(next.x),roundf(next.y),roundf(next.z)};
    largest=(std::max)(largest,distance(next,p));
    assert(largest<=.35f*M);
    return next;
}
template<class T,size_t N> void section(rooms::File& file,const char* tag,const T (&rows)[N]) {
    const uint32_t stride=sizeof(T);
    const uint64_t start=file.raw.size(), size=sizeof rows;
    size_t off=32+24*file.count++;
    memcpy(file.raw.data()+off,tag,4);
    memcpy(file.raw.data()+off+4,&stride,4);
    memcpy(file.raw.data()+off+8,&start,8);
    memcpy(file.raw.data()+off+16,&size,8);
    file.raw.resize(size_t(start+size));
    memcpy(file.raw.data()+start,rows,sizeof rows);
}
void fixture() {
    rooms::File f;
    f.raw.resize(32+4*24);
    rooms::Plan plan[2]{};
    rooms::Use use[]={
        {"neck_kc_b",{0,0,0},-1090},{"neck_kc_b#2",{0,0,-5},-1090},
        {"neck_kc_a",{0,0,-9},-1090},{"neck_kc_a",{0,0,-15},-1090},
        {"neck_kc_a#2",{0,0,-6},-1090},{"neck_kc_a",{0,0,0},-1090},
        {"fall_1",{6,0,6},-1000}};
    for (int i=0;i<2;++i) {
        strcpy_s(plan[i].name,i?"kc_b":"kc_a");
        plan[i].uses[0]=i?4:0; plan[i].uses[1]=i?3:4;
        plan[i].hi[1]=17;
        houses[i].along[i]=1;
        houses[i].o[0]=originA.x; houses[i].o[1]=i?originB.y:originA.y; houses[i].o[2]=originA.z;
    }
    const w::Row rows[]={
        {"turn",0,w::Turn,{-3,-.2f,-2},{3,0,2},{5,0,-5},{5,0,-5},{0,1,0},62.831853f,0,60,0},
        {"lift",0,w::Slide,{-1,-.3f,-1},{1,0,1},{-4,0,-4},{-4,3,-4},{},0,0,3,0},
        {"chain",0,w::Swing,{-.1f,-3,-.1f},{.1f,0,.1f},{0,6,6},{0,6,6},{},0,0,2,3},
        {"tide",1,w::Level,{5,0,5},{9,0,9},{0,.4f,0},{0,1.4f,0},{},0,0,1,0}};
    const rooms::Model models[]={{"turn"},{"lift"},{"chain"}};
    section(f,"PLAN",plan); section(f,"WORK",rows); section(f,"USES",use); section(f,"MODL",models);
    w::open(f,[](int i)->const rooms::House* { return houses+i; });
}
void necks() {
    P p=originA+P{-4*M,0,-3*M};
    for (int i=0;i<14;++i) p=tick(0,p,{0,0,93});
    for (int i=0;i<17;++i) p=tick(0,p,{100,0,0});
    p.x+=100;
    P eye=p+P{-1040,674,72},aim=p+P{90,530,17};
    auto s=w::step(0,p,true);
    assert(s.cut && s.room==1);
    P q=s.move.point(p);
    assert(distance(q,originB+P{0,0,-64})<.1f);
    assert(distance(s.move.point(eye)-q,{72,674,1040})<.1f);
    assert(distance(s.move.point(aim)-q,{17,530,-90})<.1f);
    assert(distance(s.move.vector({90,-3,7}),{7,-3,-90})<.1f);
    for (int i=0;i<17;++i) q=tick(1,q,{0,0,-100});
    for (int i=0;i<14;++i) q=tick(1,q,{93,0,0});
    // Second pair is not the first one again. Walk back over it immediately.
    tick(0,originA+P{-51,0,5*M});
    s=w::step(0,originA+P{49,0,5*M},true);
    assert(s.cut && distance(s.move.point(originA+P{49,0,5*M}),originB+P{-6*M,0,-49})<.1f);
    assert(w::step(1,originB+P{-6*M,0,51},true).cut);
    tick(0,originA+P{-51,0,9*M});
    s=w::step(0,originA+P{49,0,9*M},true);
    assert(s.cut && s.room==0 && distance(s.move.point(originA+P{49,0,9*M}),originA+P{-49,0,15*M})<.1f);
    tick(0,originA+P{-149,0,15*M});
}
void works() {
    const P start=originA+P{7*M,0,5*M};
    P p=tick(0,start);
    assert(w::here() && w::boxes().size()==2);
    w::set("turn",2);
    const auto t=std::chrono::steady_clock::now();
    for (int i=0;i<1800;++i) p=tick(0,p);
    const double us=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-t).count()/1800;
    printf("Ten turns: %.3f units drift, %.3f us/step including outlines\n",distance(start,p),us);
    assert(w::at("turn")==1 && distance(start,p)==0);
    p=tick(0,originA+P{-4*M,0,4*M});
    w::push("lift");
    p=tick(0,p);
    const float first=w::at("lift");
    assert(first>0 && first<.02f);
    p=tick(0,p);
    assert(w::at("lift")==first);
    w::set("lift",1);
    for (int i=0;i<89;++i) p=tick(0,p);
    assert(p.y==originA.y+3*M && w::at("lift")==1);
    const auto& box=w::boxes()[1];
    float origin[]={p.x,p.y-64,p.z-900}, direction[]={0,0,1800}, normal[3], t0=1;
    assert(walls::pierce(box,origin,direction,t0,normal) && normal[2]<-.99f);
    walls::Hit hit;
    walls::sweep(box,origin[0],origin[2],0,1800,110,p.y-64,0,hit);
    assert(hit.t<t0 && hit.t>.1f);
    w::set("lift",0);
    P grip=p+P{0,-870,-M-101};
    auto s=w::step(0,grip,false,box.index);
    w::Motion m;
    assert(s.carried && w::follow(-3,m) && m.point(grip).y<grip.y-14 && distance(m.point(grip),s.move.point(grip))<.1f);
    std::vector<roomgl::Extra> extras;
    std::vector<roomgl::Screen> water;
    w::dress(extras,water);
    assert(extras.size()==3 && water.empty() && fabsf(extras[1].p[1]-3*float(89)/90)<.001f);
    P dry=originB+P{4*M,0,6*M};
    tick(1,dry);
    P step=originB+P{6*M,.48f*M,6*M};
    tick(1,step);
    assert(!w::wet(step));
    auto wet=w::step(1,originB+P{6*M,0,6*M},true);
    assert(wet.splash && !wet.reset && w::pace()<.9f && w::boxes().empty());
    w::dress(extras,water);
    assert(water.size()==1 && water[0].water[0][3]>0 && water[0].water[2][3]>0);
    w::set("tide",1);
    for (int i=0;i<30 && !wet.reset;++i) wet=w::step(1,originB+P{6*M,0,6*M},true);
    assert(!wet.reset && w::level("tide")>.9f && w::wet(step));
    w::Water pool;
    assert(w::water(step,pool) && pool.deep(originB.y));
    assert(w::wet(6,.48f,6) && !w::wet(6,1.5f,6) && !w::wet(6,-1,6));
    assert(!w::water(dry,pool));
    w::swimmer(1,900);
    assert(w::diving() && w::breath()==.5f);
    w::set("tide",0);
    for (int i=0;i<30;++i) assert(!w::step(1,step,false).reset);
    assert(w::water(step,pool) && !pool.deep(originB.y) && !w::wet(step));
    w::swimmer(2,1800);
    assert(!w::diving() && w::breath()==1);
}
void grips() {
    using namespace climb;
    Hold rows[]={{{0,-6300,0},{700,-6300,0},0,1,Ledge,Top,1800},
                 {{0,-16300,0},{700,-16300,0},0,1,Ledge,Top,1800},
                 {{1100,-17000,0},{1100,-13500,0},0,1,Pipe,Sound}};
    uint32_t cells[129*129]={};
    std::fill(cells+1,cells+129*129,3);
    Space space{};
    assert(space.table.bind(rows,sizeof rows,cells,sizeof cells));
    tick(0,originA);
    w::limits(space.table.low,space.table.high);
    Tick t;
    t.face={0,0,-1}; t.air=true; t.key.action=true;
    t.p={350,-17170,101};
    Motion m;
    m.step(space,t);
    assert(m.move==Hang && m.grip.row==1);
    rows[1].flags=Hands|Top;
    m={}; m.step(space,t);
    assert(m.move==Hang);
    t.key.up=1;
    for (int i=0;i<12;++i) m.step(space,t);
    assert(m.move==Hang && !m.stand);
    Hold overlap=rows[1];
    overlap.flags=Top;
    space.table.moving=&overlap; space.table.extra=1;
    m={}; m.step(space,t);
    assert(m.move==Hang && m.grip.row==-1);
    for (int i=0;i<12;++i) m.step(space,t);
    assert(m.move==Hang && !m.stand);
    space.table.extra=0;
    rows[1].flags=Top;
    m={}; t.p={1100,-17000,101}; t.key.up=1;
    for (int i=0;i<20;++i) { m.step(space,t); t.p=m.p; }
    assert(m.move==Clinging && m.p.y>-16900);
    Hold rim={{1800,-16300,0},{2400,-16300,0},0,1,Ledge,Top,1800,unsigned(-3)};
    space.table.moving=&rim; space.table.extra=1;
    m={}; t.p={2100,-17170,101}; t.key.up=0;
    m.step(space,t);
    assert(m.move==Hang && m.grip.h.owner==unsigned(-3));
    // No mapped handholds on the next stretch of stone.
    space.probe=[](Point a,Point b,Contact& hit) {
        if (a.z>0 || b.z<0 || b.z-a.z<.01f) return false;
        float h=-a.z/(b.z-a.z);
        hit={}; hit.at={a.x+(b.x-a.x)*h,a.y+(b.y-a.y)*h,0};
        hit.n={0,0,-1}; hit.matter=cityphys::STONE; hit.quality=hold(hit);
        return true;
    };
    m={}; t={}; t.face={0,0,1}; t.p={3500,-15600,-125}; t.run=t.key.action=true;
    m.step(space,t);
    assert(m.move==Wall);
}
struct Vault {
    walls::Outline ceiling{};
    Vault() {
        const float x[]={-2000,2000,2000,-2000},z[]={-2000,-2000,2000,2000};
        assert(walls::hull(x,z,4,ceiling));
        ceiling.low=16*M; ceiling.high=17*M;
    }
    hook::Hit ray(hook::V p,hook::V q) const {
        float t=1,n[3],o[]={p.x,-p.y,p.z},d[]={q.x-p.x,p.y-q.y,q.z-p.z};
        if (!walls::pierce(ceiling,o,d,t,n)) return {};
        return {true,hook::mix(p,q,t),{n[0],-n[1],n[2]},8};
    }
    void edges(hook::V p,hook::Search& search) { search.vault(ray(p,p+search.dir*search.range)); }
    float floor(hook::V) { return 0; }
    hook::V solid(hook::V,hook::V p,float,hook::V&) { return p; }
};
void rope() {
    using namespace hook;
    Vault v;
    for (float h : {2.7f*M,17*M}) {
        v.ceiling.low=h; v.ceiling.high=h+100;
        const auto way=[&](const sight::V& p,const sight::V& q) {
            const float o[]={p.x,p.y,p.z},d[]={q.x-p.x,q.y-p.y,q.z-p.z}; float n[3],t=1;
            walls::pierce(v.ceiling,o,d,t,n);
            return t;
        };
        sight::State s;
        sight::V eye{0,h+350,960},look{0,h-450,0};
        sight::behind({0,h-450,0},eye,look,s,.03f,9000,way);
        assert(eye.y<h-40 && eye.z>0);
        eye=sight::V{0,h-220,960}; look=sight::V{0,h-450,0}; s=sight::State{};
        sight::behind({0,h-450,0},eye,look,s,.03f,9000,way);
        assert(eye.z==960);
    }
    V hand{0,-2*M,0};
    Search search{hand,unit({.1f,-1,0}),22*M,false};
    Target target=search.best(v);
    assert(target && !target.edge.top);
    Shot shot;
    shot.fire(hand,search.dir,search.range,target);
    for (int i=0;i<10 && shot.state==Flight::Out;++i) shot.step(v,hand,search.range);
    assert(shot.state==Flight::Bite);
    P pivot;
    float span;
    int id=w::chain(originA+P{0,3*M,-6*M},pivot,span);
    assert(id==-4 && span==3*M);
    Rope r;
    r.attach({0,-6*M,0},{0,-3*M,0},{76,0,0},span);
    float wide=0;
    for (int i=0;i<180;++i) {
        const V prev=r.hand;
        assert(r.step(v,{}));
        largest=(std::max)(largest,len(prev-r.hand));
        assert(len(prev-r.hand)<.35f*M && fabsf(r.span()-span)<1);
        wide=(std::max)(wide,fabsf(r.hand.x));
        w::swing(id,originA+P{r.hand.x,-r.hand.y,-6*M});
        w::step(0,originA+P{r.hand.x,-r.hand.y-reach,-6*M},false);
    }
    assert(wide>M);
    printf("Vault bite %d ticks, swing %.3f m, max step %.3f m\n",shot.age,wide/M,largest/M);
}
// Height in the native control frame is exact, including below click 127.
// The original pit / sky pairs and floor data must survive every turn.
void sectors() {
    std::vector<uint8_t> level(254*tr1::ROOM_STRIDE), grid(2*25*tr1::SECTOR_STRIDE,73);
    for (int i=0;i<2;++i) {
        auto* r=level.data()+(i?179:253)*tr1::ROOM_STRIDE;
        r[tr1::ROOM_FLAGS]=uint8_t(i);
        *reinterpret_cast<int16_t*>(r+tr1::ROOM_NX)=*reinterpret_cast<int16_t*>(r+tr1::ROOM_NZ)=5;
        *reinterpret_cast<uint8_t**>(r+tr1::ROOM_SECTORS)=grid.data()+i*25*tr1::SECTOR_STRIDE;
    }
    const auto original=grid;
    auto& g=w::poolGrid;
    int32_t y=45081;
    assert(!g.begin(level.data(),254,0,y,2560,44016,48000) && y==45081 && !g.count);
    for (int line : {44016,43957,43913,44111}) {
        const int old=y;
        assert(g.begin(level.data(),254,2560,y,2560,line,48000));
        const auto* a=grid.data()+12*tr1::SECTOR_STRIDE;
        const auto* b=a+25*tr1::SECTOR_STRIDE;
        assert(g.owns(a) && g.owns(b) && !g.owns(grid.data()));
        assert(a[tr1::SECTOR_PIT]==179 && b[tr1::SECTOR_SKY]==253);
        assert(a[tr1::SECTOR_FLOOR]==0 && b[tr1::SECTOR_CEILING]==0);
        assert(y==old-line && g.bottom==48000-line);
        y-=17;
        g.end();
        assert(y==old-17 && original==grid && !g.count);
    }
    puts("Native water grid: exact moving datum, 18 sectors restored");
}
void hard() {
    rooms::File f;
    f.raw.resize(32+4*24);
    rooms::Plan plans[96]{};
    strcpy_s(plans[0].name,"kc_walk"); strcpy_s(plans[1].name,"kc_home");
    strcpy_s(plans[95].name,"kc_drain");
    const w::Row rows[]={
        {"plate",95,w::Crumble,{-1,-.18f,-2},{1,0,2},{},{},{},0,0,1.1f,0},
        {"door",95,w::Slide,{-1,-.1f,-1},{1,0,1},{4,0,0},{4,6,0},{},0,0,3,9},
        {"",95,w::Slope,{},{},{2,1,1},{4,-1,1},{},0,0,1,1},
        {"",95,w::Rough,{1,0,2},{1,3,5},{},{},{},0,0,1,0},
        {"still",95,w::Level,{-5,-2,-5},{5,1,5},{0,1,0},{0,1,0},{},0,0,1,0},
        {"",95,w::Flow,{-1,-2,-1},{1,0,1},{},{},{1.6f,0,0},0,1.5707963f,1,0},
        {"fast",95,w::Turn,{-3,-.2f,-2},{3,0,2},{-5,0,0},{-5,0,0},{0,1,0},6.2831853f,0,2,0}};
    const rooms::Model models[]={{"plate"}};
    section(f,"PLAN",plans); section(f,"WORK",rows); section(f,"MODL",models);
    w::open(f,[](int)->const rooms::House* { return houses; });
    for (int i:{0,1}) {
        tick(i,originA);
        assert(!w::limited() && w::rough(originA) && w::hookable(0));
    }
    tick(95,originA);
    assert(w::limited() && !w::rough(originA) && w::rough(originA+P{M,2*M,-4*M}));
    for (int kind=0;kind<9;++kind) assert(w::hookable(kind)==(kind>0 && kind<8 && kind!=5));
    int8_t tx=0,tz=0;
    assert(w::slope(originA+P{3*M,0,-M},tx,tz) && tx==-4 && tz==0);
    assert(!w::slope(originA+P{3*M,0,-3*M},tx,tz));
    assert(!w::slope(originA+P{3*M,2*M,-M},tx,tz));
    w::Water a;
    assert(w::water(originA,a) && a.deep(originA.y));
    assert(a.drift.z>23 && a.swim({0,0,-85}).z>4);
    assert(w::water(originA+P{0,M/2,0},a) && a.drift.z==0);
    assert(!w::water(originA+P{0,-3*M,0},a));
    assert(w::boxes().size()==3);
    for (int i=1;i<33;++i) tick(95,originA);
    std::vector<roomgl::Extra> extras;
    std::vector<roomgl::Screen> screens;
    w::dress(extras,screens);
    assert(extras.size()==1 && extras[0].p[0]!=0 && screens.size()==1 && screens[0].bed==-2);
    assert(w::sound(-2));
    tick(95,originA);
    assert(!w::sound(-2) && w::gone(originA) && w::boxes().size()==2);
    const P away=originA+P{0,0,4*M};
    for (int i=0;i<12;++i) tick(95,away);
    extras.clear(); w::dress(extras,screens);
    assert(extras.size()==1 && extras[0].p[1]<-.7f);
    for (int i=12;i<1199;++i) tick(95,away);
    assert(!w::sound(-2));
    tick(95,away); assert(w::sound(-2));
    w::crumble("plate");
    for (int i=0;i<33;++i) tick(95,away);
    assert(w::gone(originA));
    tick(0,away); tick(95,away);
    assert(w::sound(-2) && !w::gone(originA));
    P p=originA+P{4*M,0,0};
    w::set("door",1);
    for (int i=0;i<90;++i) p=tick(95,p);
    assert(w::at("door")==1 && p.y==originA.y+6*M);
    w::set("door",0);
    for (int i=0;i<270;++i) {
        p=tick(95,p);
        if (i==134) assert(fabsf(w::at("door")-.5f)<.001f);
    }
    assert(w::at("door")==0 && p.y==originA.y);
    p=originA+P{-3*M,0,0};
    w::set("fast",1);
    for (int i=0;i<60;++i) p=tick(95,p);
    assert(distance(p,originA+P{-3*M,0,0})<1);
    puts("Room 96: current, rough, slope, hook, crumble 33+1200 ticks, lift 90/270, fast turn 60");
}
int main() {
    fixture(); necks(); works(); grips(); rope(); sectors(); hard(); w::close();
    assert(!w::here() && w::at("lift")==0);
    puts("ALL PASS city_wild");
}
