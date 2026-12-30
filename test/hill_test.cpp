// hill_test [old/city.trc new/city.trc]. Also accepts HILL_OLD and HILL_NEW.
// Every run exercises the floating field and room swaps without a game.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "../src/her_sim.h"
#include "../src/hill_rooms.h"
#include "../src/city_net.h"
#include "../src/vehicle_sim.h"
#include "../src/bike_sim.h"
#include "../src/pace.h"
#include <fstream>
#include <sstream>
#include <cassert>
#include <random>
#include <thread>
#include <chrono>
#include <limits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>

using namespace trmod;
namespace cp=cityphys;
namespace {
city::File town;
constexpr float m=434, cx=262*1024, cz=760*1024;
const void* section(const char* name,size_t& n) { return town.get<uint8_t>(name,n); }
void open(const wchar_t* name) {
    cp::close();
    town={};
    std::string why;
    if (!town.load(name,why) || !cp::load(section,why)) {
        printf("cannot open %ls (%s)\n",name,why.c_str());
        std::exit(2);
    }
}
void rooms() {
    using R=city::HillRooms;
    R r;
    std::vector<uint8_t> data(254*tr1::ROOM_STRIDE), old[2], sea(4096*4096), light[2];
    for (auto& l:light) {
        l.assign(size_t(R::old)*R::old*R::side,110);
        for (int j=0;j<R::side;++j) l[(33*R::old+7)*size_t(R::side)+j]=uint8_t(3+j);        // one sector by a lamp
    }
    auto* base=data.data();
    auto* a=base+253*tr1::ROOM_STRIDE;
    auto* b=base+179*tr1::ROOM_STRIDE;
    for (auto* p:{a,b}) {
        auto& v=old[p==b];
        v.resize(R::old*R::old*R::stride);
        for (size_t j=0;j<v.size();j+=R::stride) {
            v[j+8]=v[j+10]=255;
            v[j+9]=v[j+11]=129;
        }
        v[21*R::old*R::stride]=37;
        R::put(p,v.data(),light[p==b].data(),R::old);
        R::field<int>(p,tr1::ROOM_X)=-181*1024;
        R::field<int>(p,tr1::ROOM_Z)=487*1024;
    }
    b[tr1::ROOM_FLAGS]=1;
    sea[3200*4096+99]=6;
    assert(!r.open(base,nullptr));
    R::field<int16_t>(b,tr1::ROOM_NZ)--;
    assert(!r.open(base,sea.data()));
    R::field<int16_t>(b,tr1::ROOM_NZ)++;
    for (int turn=0;turn<2;++turn) {
        assert(r.open(base,sea.data()) && r.open(base,sea.data()));
        for (int i=0;i<513;++i) {
            assert(!memcmp(r.air.at(i,0),old[0].data()+i*514*12,513*12));
            assert(!memcmp(r.sea.at(i,0),old[1].data()+i*514*12,513*12));
        }
        assert(r.air.at(801,25)[8]==179 && r.sea.at(801,25)[10]==253);
        assert(r.air.at(263,1011)[8]==255 && r.air.at(263,1011)[9]==10);
        assert(r.air.at(1025,33)[9]==129 && r.air.at(300,1025)[9]==129);
        assert(R::extra(82*1024,1498*1024) && !R::extra(0,999*1024));
        assert(R::height(2560-360*434)==-153680 && R::height(-32512)!=tr1::NO_HEIGHT);
        // The light on whoever stands there: the old sectors keep theirs, the hill has the open country's.
        for (auto* p:{a,b}) {
            const auto* cube=R::field<uint8_t*>(p,R::CUBES);
            assert(cube[(33*size_t(R::edge)+7)*R::side+5]==8 && cube[(33*size_t(R::edge)+8)*R::side+5]==110);
            assert(cube[(263*size_t(R::edge)+1011)*R::side+23]==110 && cube[size_t(R::edge)*R::edge*R::side-1]==110);
        }
        r.close(base);
        assert(R::field<uint8_t*>(a,R::CUBES)==light[0].data() && R::field<uint8_t*>(b,R::CUBES)==light[1].data());
        assert(R::first(a)==old[0].data() && R::first(b)==old[1].data());
        assert(R::field<int16_t>(a,tr1::ROOM_NZ)==514);
    }
    puts("rooms: old rows, doors, wet/dry, outer walls, 360 m, 2 swaps OK");
}
void field() {
    Hill h;
    struct { int head[8]; float y[4]; } p={{4,5,2,2},{100000,100020,101000,101200}};
    assert(!h.load(&p,sizeof p-1,10));
    p.head[2]=INT_MAX;
    assert(!h.load(&p,sizeof p,10));
    p.head[2]=2;
    p.y[3]=std::numeric_limits<float>::quiet_NaN();
    assert(!h.load(&p,sizeof p,10));
    p.y[3]=101200;
    assert(h.load(&p,sizeof p,10));
    assert(h.at(4.5f*512,5.5f*512)==100555 && h.at(5*512,6*512)==101200);
    assert(h.inside(5,6) && !h.inside(5,6.01f));
    int8_t x,z;
    assert(!Hill::tilt({.7f,0},false,x,z));
    assert(Hill::tilt({.7f,0},true,x,z));
    assert(Hill::tilt({.6f,-.6f},false,x,z) && x==4 && z==-4);
    assert(Hill::footing({1.2f,0})==Hill::Wall);
    Brace c;                                                   // free slide, then a boulder, then a pace aside
    float along=0;
    for (int i=0;i<20;++i) assert(c.slides(true,along+=30,0));
    int n=0;
    while (c.slides(true,along+(n&1)*20,0)) ++n;
    assert(n>4 && n<12);
    for (int i=0;i<90;++i) assert(!c.slides(true,along,i*3.f));
    assert(c.on && c.slides(true,along,400) && !c.on);
    assert(Hill::tilt({0,3.f},false,x,z) && x==0 && z==4);
}
// A bare 64 block field. The central strip rises towards +z and
// the second strip is too steep even for a running start.
void grades() {
    static int16_t base[129*129]={};
    static uint8_t soil[256*256]={};
    static struct { int head[8]; float y[129*129]; } slab={{0,0,129,129},{}};
    for (int i=0;i<129;++i) for (int j=0;j<129;++j)
        slab.y[i*129+j]=60000+(j-64)*512*std::tan((i<64 ? 42.f : 58.f)*bike::kPi/180);
    // A low ridge entirely between two clear ends in a single ray cell.
    slab.y[4*129+4]=60000;
    slab.y[4*129+5]=slab.y[5*129+4]=60500;
    slab.y[5*129+5]=59000;
    const auto get=[](const char* tag,size_t& bytes)->const void* {
        if (!strcmp(tag,"SURF")) { bytes=sizeof soil; return soil; }
        if (!strcmp(tag,"HGHT")) { bytes=sizeof base; return base; }
        if (!strcmp(tag,"HILL")) { bytes=sizeof slab; return &slab; }
        bytes=0; return nullptr;
    };
    std::string why;
    assert(cp::load(get,why));
    const float a[]={2048,60080,2048},to[]={2304,60080,2304};
    const auto crest=cp::ray(a,to,1u<<cp::GROUND);
    assert(crest.hit && std::abs(crest.t-.2f)<1e-5f);
    her::World world;
    her::Body b;
    b.p={16000,60000,32768};
    b.useStride=true;
    for (int k=0;k<80;++k) {
        b.tick(world,{});
        assert(!b.air && b.sliding);
    }
    const float descent=(60000-b.p.y)/m;
    assert(descent>6);
    her::Keys jump;
    jump.jump=true;
    b.tick(world,jump);
    assert(b.air && b.fall<0);
    int air=1;
    while (b.air && air<100) { b.tick(world,{}); ++air; }
    assert(b.landed && air>15 && air<100);
    b={}; b.useStride=true;
    b.p={48000,60000,32768};
    for (int i=0;i<100;++i) b.tick(world,{0,1});
    printf("42 degrees: slid %.2f m down, jump and land %d ticks. 58 degrees: advanced %.2f units uphill\n",descent,air,b.p.z-32768);
    assert(b.p.z<=32768 && b.p.y<=60001);                      // a face as steep as that takes her down again, never up
    cp::close();
}
struct Answer {
    float y, at[3], normal[3], t, pos[3], wall[3], done, over, on;
    int material, hit, index, barrier, id, surface, chunk[4], mesh, count;
};
std::vector<Answer> survey() {
    size_t n;
    const auto* s=town.get<uint8_t>("SURF",n);
    const auto* chunks=town.get<city::Chunk>("CHNK",n);
    const auto* mesh=town.get<city::Mesh>("MESH",n);
    std::mt19937 random(1997);
    std::vector<Answer> answers(20000);
    for (auto& q:answers) {
        const float x=1100.f+random()%522000,z=1100.f+random()%522000;
        const float dx=float(random()%2001)-1000,dz=float(random()%2001)-1000;
        q.y=cp::ground(x,100,z);
        const float a[]={x,q.y+float(random()%3600)+15,z},b[]={x+dx,q.y-180,z+dz};
        const auto r=cp::ray(a,b);
        q.t=r.t; q.hit=r.kind; q.index=r.index; q.material=r.matter;
        cp::Walk w{{x,q.y,z},{x+dx,q.y,z+dz}};
        w.who=-1;
        const auto c=cp::slide(w);
        q.done=c.done; q.over=c.over; q.on=c.on; q.id=c.index; q.barrier=c.kind;
        for (int i=0;i<3;i++) {
            q.at[i]=r.at[i]; q.normal[i]=r.normal[i]; q.pos[i]=c.pos[i]; q.wall[i]=c.normal[i];
        }
        q.surface=s[int(x/256)*town.size*4+int(z/256)];
        auto& row=chunks[int(x/32768)*(town.size/town.chunk)+int(z/32768)];
        for (int i=0;i<2;++i) { q.chunk[i]=row.cells[i]; q.chunk[i+2]=row.things[i]; }
        q.mesh=mesh[row.mesh].base; q.count=mesh[row.mesh].count[0];
    }
    return answers;
}
int differences(const std::vector<Answer>& before,const std::vector<Answer>& after) {
    int errors=0;
    for (size_t i=0;i<before.size();++i) if (memcmp(&before[i],&after[i],sizeof(Answer))) ++errors;
    return errors;
}
void rim(const Hill& h) {
    size_t n;
    const auto* y=town.get<int16_t>("HGHT",n);
    assert(y && n==2049*2049 && h.u0==0 && h.v0==1024 && h.nu==2049 && h.nv==1025);
    int count=0;
    for (int i=0;i<h.nu;++i) for (int j=0;j<h.nv;++j) {
        if (i && j && i+1<h.nu && j+1<h.nv) continue;
        assert(h.at(512.f*i,512.f*(j+h.v0))==y[i*2049+j+h.v0]);
        ++count;
    }
    printf("rim: %d nodes equal\n",count);
}
void stream() {
    for (float x:{cx,900*1024.f}) {
        float at[]={x,cp::ground(x,0,cz),cz};
        const auto start=std::chrono::steady_clock::now();
        do {
            cp::step(at);
            assert(std::chrono::steady_clock::now()-start<std::chrono::seconds(12));
            std::this_thread::yield();
        } while (cp::stats().waiting);
        const auto s=cp::stats();
        printf("Jolt at %.0f,760: %d chunks, %d waiting, %d lost\n",x/1024,s.chunks,s.waiting,s.lost);
        assert(s.chunks>0 && !s.lost);
    }
}
void heights(const Hill& h) {
    std::mt19937 rng(760);
    double maxHeight=0,maxRay=0;
    traffic::Net net;
    std::string why;
    assert(net.bind(town,why));
    for (int i=0;i<20000;++i) {
        const float x=cx+int(rng()%340000)-170000,z=cz+int(rng()%340000)-170000;
        const int u=int(x/512)-h.u0,v=int(z/512)-h.v0;
        const double a=x/512-h.u0-u,b=z/512-h.v0-v;
        const float* p=h.samples+u*h.nv+v;
        const double y=(1-a)*((1-b)*p[0]+b*p[1])+a*((1-b)*p[h.nv]+b*p[h.nv+1]);
        const float f=cp::ground(x,0,z);
        maxHeight=std::max(maxHeight,std::abs(y-f));
        assert(net.height(x,z)==f);
        const float dx=i%2 ? 0.f : 120.f,dz=i%2 ? 0.f : -92.f;
        const float from[]={x-dx,f+7000,z-dz},to[]={x+dx,f-7000,z+dz};
        const auto q=cp::ray(from,to,1u<<cp::GROUND);
        assert(q.hit);
        maxRay=std::max(maxRay,std::abs(y-q.at[1]));
    }
    printf("20000 heights max %.4f mm, 20000 rays max %.4f mm\n",maxHeight*1000/m,maxRay*1000/m);
    assert(maxHeight<=.434 && maxRay<=4.34);
}
void travel() {
    her::World world;
    world.bind(section,&town);
    assert(world.table.side==256 && world.table.count>0);
    for (int route=0;route<5;++route) {
        her::Body body;
        body.useStride=true;
        body.p={cx,0,cz-m*(route==0 ? 500 : route==1 ? 20 : route==2 ? 240 : 340)};
        if (route==2) body.p.x-=m*85;
        if (route==4) body.p={cx+150*m,0,cz};
        body.p.y=cp::ground(body.p.x,0,body.p.z);
        const auto begin=body.p;
        int air=0,land=0;
        float dy=0,gap=0,km=0,drop=0;
        const int ticks=route==4 ? 470 : route==2 ? 1500 : route==3 ? 1800 : 3500;
        for (int i=0;i<ticks;++i) {
            const auto old=body.p;
            her::Keys k;
            if (route==0) k.z=1;
            else if (route==1) k.z=-1;
            else if (route==3) {
                const float x=old.x-cx,z=old.z-cz,r=hypotf(x,z),fix=(340*m-r)/500;
                k.x=(-z+x*fix)/r; k.z=(x+z*fix)/r;
            } else k.x=1;
            body.tick(world,k);
            km+=hypotf(body.p.x-old.x,body.p.z-old.z)/m;
            air+=body.air; land+=body.landed;
            if (body.landed) drop=body.drop/m;
            dy=std::max(dy,std::abs(body.p.y-old.y));
            gap=std::max(gap,std::abs(cp::ground(body.p.x,body.p.y,body.p.z)-body.p.y));
        }
        printf("route %d: %d ticks %.2f m, dy %.2f m, air %d land %d drop %.2f m, max step %.2f max gap %.2f units\n",
               route,ticks,km,(body.p.y-begin.y)/m,air,land,drop,dy,gap);
        assert(km>ticks*.06f);
        if (route==0) assert(body.p.y>begin.y+100*m);
        if (route==1) assert(body.p.y<begin.y-100*m);
        if (route==4) assert(air>20 && land==1 && drop>40);
        else assert(!air && dy<foot::kStepUp && gap<1);
    }
}
}
namespace trmod::city {
const void* section(const char* name,size_t& n) { return ::section(name,n); }
}
#include "hill_drive.inl"
int wmain(int argc,wchar_t** argv) {
    setvbuf(stdout,nullptr,_IONBF,0);
    field(); rooms(); grades();
    const auto* old=argc>1?argv[1]:_wgetenv(L"HILL_OLD");
    const auto* wide=argc>2?argv[2]:_wgetenv(L"HILL_NEW");
    if (!old && !wide) { puts("For town checks pass the two city.trc paths"); return 0; }
    assert(old && wide);
    open(old);
    auto a=survey();
    open(wide);
    auto b=survey();
    printf("20000 old queries, %d differences\n",differences(a,b));
    assert(!differences(a,b));
    const auto count=std::count_if(a.begin(),a.end(),[](const Answer& q){return q.barrier!=cp::NOTHING;});
    printf("%d contacts, including walls and buildings\n",int(count));
    assert(count>0);
    b[999].surface^=1;
    assert(differences(a,b)==1);
    Hill h;
    assert(h.load(town) && h.at(cx,cz)==240*m);
    rim(h);
    heights(h);
    travel();
    drive();
    stream();
    cp::close();
    return 0;
}
