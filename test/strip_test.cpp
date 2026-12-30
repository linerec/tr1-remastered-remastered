#include "../src/strip.h"
#include "../src/plane.h"
#include <cassert>
#include <cstdio>

using namespace trmod;
using namespace strip;
// The airframe is a wall for the lens: the cabin behind her, the doorway and the wing before her.
static void lens() {
    trmod::plane::Machine b;
    b.p={40,9,-20}; b.yaw=.7f; b.pitch=.12f; b.roll=-.2f;
    const auto f=b.axes();
    const V3 her=f({-.98f,1.85f,-2.02f});
    auto to=[&](V3 a) { return b.sight(her,f(a)); };
    assert(fabsf(to({2.62f,1.85f,-2.02f})*3.6f-1.8f)<.02f);     // straight in: as far as the seat backs
    assert(to({-4.5f,1.7f,-2.4f})==1);                          // straight out
    assert(to({-1.5f,1.9f,1.5f})<.4f && to({-.98f,-2,-2.02f})<.25f);
    assert(to({-4.6f,5.2f,2.6f})<.5f && to({-4.6f,5.2f,-4.6f})>.6f);
}
// Between two ticks everything lies on one line, and what jumps does not.
static void between() {
    trmod::plane::Machine a,b;
    a.phase=b.phase=trmod::plane::Departing;
    a.p={0,100,0}; b.p={4,100,2}; a.yaw=3.1f; b.yaw=-3.1f; a.elapsed=30; b.elapsed=30.5f;
    auto c=trmod::plane::between(a,b,.25f);
    assert(fabsf(c.p.x-1)<1e-5f && fabsf(c.p.z-.5f)<1e-5f && c.yaw>3.1f && c.yaw<3.15f && c.elapsed==30.125f);
    assert(trmod::plane::between(a,b,1).p.x==4);
    b.p.x=400; assert(trmod::plane::between(a,b,.25f).p.x==400);
}
int main() {
    lens();
    between();
    assert(glide(12,100)==Amber && glide(9.63f,100)==Green && glide(7,100)==Red);
    Night s;
    s.begin();
    Input a;
    a.act=true;
    auto press=[&](V3 p) { a.feet=p; return s.step(a); };
    for(int i=0;i<16;++i) {
        V3 p=box(i), l=level(p);
        assert(gap(here(l.x,l.y,l.z),p)<.001f);
        if(!(i&1)) { assert(press(crates)==Set && s.held==2); }
        assert(press(p)==Set && s.lit==i+1 && s.held==1-(i&1));
        assert(s.lamp[i].lid==i);
    }
    assert(!s.crooked() && !s.ready && !s.cleared());
    assert(press(box(7))==Set && s.held==1);
    assert(press({-4,0,18})==Set && s.crooked()==1);
    assert(press({-4,0,18})==Set);
    assert(press(box(7))==Set && s.lit==16 && s.held==0);
    a.act=false;
    a.torch=true;
    a.ray={0,0,1};
    for(int i=0;i<5;++i) {
        a.bulb={i%2?3.2f:-1.8f,.5f,47.f+i*23};
        s.step(a);
        assert((s.sheep[i].doing==country::Lies)==(i==4));
    }
    a.act=true;
    press({-2,0,143});
    assert(s.cleared());
    for(int i=0;i<3;++i) {
        a.act=true; press(crank);
        a.act=false; for(int j=0;j<20;++j) s.step(a);
    }
    assert(s.turns==3 && !s.ready);
    a.act=true; press(cart);
    assert(s.pushing);
    a.act=false;
    for(int i=0;i<1300;++i) {
        a.feet.z+=.097f;
        a.feet.x-=i>35?.0055f:0;
        s.step(a);
    }
    assert(s.end() && s.pushing);
    s.light(12);
    a.facing=pi; a.act=true; s.step(a);
    assert(!s.ready && !s.pushing);
    a.facing=0; s.step(a);
    a.act=false; for(int j=0;j<100;++j) s.step(a);
    a.act=true; s.step(a);
    assert(s.ready && s.lit==12);
    Night repeat;
    repeat.begin(false);
    repeat.light(15);
    repeat.lit_path();
    assert(repeat.ready && !repeat.story && repeat.lit==15 && repeat.cleared());
    V3 door=hut+V3{0,0,4}, wall=hut+V3{2.5f,0,0};
    assert(!walls(door) && walls(wall));
    country::Field f;
    plane::Machine b;
    b.come(0,0,-4);
    b.landing(f,0,nullptr);
    assert(fabsf(b.speed-38)<.001f);
    float y=b.p.y;
    b.landing(f,1,nullptr);
    assert(fabsf(atanf((y-b.p.y)/38)/kit::kDeg-5.5f)<.01f);
    b.landing(f,3,nullptr);
    auto left=b.axes()(plane::gear[0]),right=b.axes()(plane::gear[1]);
    assert(b.phase==plane::Roll && fabsf(left.y)<.001f && right.y>.09f);
    float touchdown=b.p.z;
    b.landing(f,.5f,nullptr);
    assert(b.p.y>.09f);
    b.landing(f,1,nullptr);
    assert(b.pitch<0 && b.braking());
    b.landing(f,7,nullptr);
    assert(b.phase==plane::Pivot && fabsf(touchdown-b.p.z-170)<.001f);
    for(int z=20;z<=220;z+=10) {
        b.come(4,2,-4);
        V3 a{0,0,float(z)};
        for(int n=0;n<820;++n) {
            b.landing(f,1/30.f,&a);
            V3 r=b.relative(a);
            if(b.phase!=plane::Parked && r.y> -2.25f && r.z>-8 && r.z<6.5f) assert(fabsf(r.x)>=5);
        }
        assert(b.phase==plane::Parked && b.rpm==0 && b.slide==1 && b.marked>35);
    }
    float last=0;
    for(int j=0;j<34;++j) {
        V3 a=b.flat()({-2.47f+.08f*j,0,plane::hatch});
        a.y=b.floor(a,0);
        assert(a.y>=last-.001f && a.y<last+.11f && !b.keep_clear(a));
        last=a.y;
    }
    assert(last==plane::sill);
    plane::Flight trip;
    trip.start(plane::Out,b);
    V3 lastP=b.p;
    bool house=false,pier=false,docks=false;
    int passed=0;
    for(int j=1;j<=1350;++j) {
        bool done=trip.advance(b,f,false);
        assert(done==(j==1350));
        if(done) break;
        assert(b.ticket()==(j>=1050));
        if(b.ticket()) assert(b.grip().x<-1.4f && b.grip().z<plane::hatch+.75f);
        assert(kit::length(lastP-b.p)<4.2f && b.p.y>=-.2f);
        for(int i=0;i<16;++i) if(lastP.z<box(i).z && b.p.z>=box(i).z && fabsf(b.p.x)<9) passed|=1<<i;
        lastP=b.p;
        V3 w=world(b.p)*(m/1024);
        V3 door=trip.seat(b);
        assert(fabsf(kit::length(door-b.p)-kit::length({-.98f,1.24f,-2.02f}))<.001f);
        house|=w.x>=27 && w.x<71 && w.z>40 && w.z<80 && b.p.y>60;
        pier|=hypotf(w.x+180-337.4f,w.z-488-87.5f)<85 && b.p.y>125;
        docks|=hypotf(w.x+180-411,w.z-488-327)<65 && b.p.y>125;
    }
    assert(passed==65535 && house && pier && docks);
    trip.start(plane::Back,b);
    for(int j=1;j<=750;++j) assert(trip.advance(b,f,false)==(j==750));
    for(auto direction:{plane::Out,plane::Back}) {
        trip.start(direction,b);
        assert(trip.advance(b,f,true) && trip.way==plane::None && b.phase==plane::Parked);
    }
    flying=true;
    assert(!poll(0x200000u) && skip.exchange(false));
    flying=false;
    plane::departed=true;
    assert(plane::away() && !plane::away());
    plane::home(); assert(plane::returning.exchange(false));
    puts("45 s past 16 lamps, out by house, pier and dock, 25 s home, both cuts, Esc and one quest handoff");
    puts("38 m/s, 5.5 degrees, port wheel, bounce, reverse, 170 m, 21 clearance walks, steps and cabin");
    puts("16 lamps, reposition, four sheep by torch, fifth by hand, three swings, wrong and right approach, short by four");
}
