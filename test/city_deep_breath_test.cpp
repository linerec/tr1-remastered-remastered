// Link with city_deep.cpp, city_deep_folk.cpp, city_deep_sound.cpp.
// The approach is timed at her feet, not from the instant the car appears.
#include "city_deep_picture.h"
#include "city_deep_sound.h"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <string>
namespace trmod { namespace city {
unsigned people_look(const char*,uint32_t k) { return k%32767; }
uint16_t people_wears(unsigned,uint32_t k) { return uint16_t(k); }
float people_pace(unsigned,Act,Manner,uint8_t) { return 1.35f; }
} }
using namespace trmod::city;
using namespace trmod::city::deep;
static int failed=0;
#define CHECK(x) do { if (!(x) && ++failed<=20) std::printf("failed %d %s\n",__LINE__,#x); } while (0)
constexpr float tick=1.f/30;

static void schedule(const Travel& layout,int l,float x) {
    Travel t=layout;
    t.room=platform(l);
    t.hour=9; t.rate=0;
    const Spot r=t.rail(l).p;
    t.her={r.x+x,r.y-.8f,r.z};
    const float at=kStop-std::sqrt((kCars*kCar-2*x*t.ahead_of(l))/kPull);
    t.clock=offset(l)+40*kEvery+at-10;
    Sound sound;
    int horn=0, brake=0, hit=0;
    int order=0;
    for (int i=1;i<=302 && !t.down;++i) {
        t.step(tick);
        const Warning w(t.coming);
        const float left=10-i*tick;
        CHECK(std::fabs(t.coming-left)<.001f);
        const int stage=(w.rail>0)+(w.wind>0)+(w.glow>0)+(w.rumble>0);
        CHECK(stage==order || stage==order+1);
        order=stage;
        CHECK(w.rail>0 || left>=8.999f);
        CHECK(w.wind>0 || left>=6.999f);
        CHECK(w.glow>0 || left>=4.999f);
        CHECK(w.rumble>0 || left>=3.999f);
        if (left<6.5f) CHECK(mouse_out(t,l,x)==0);
        sound.step(t,1,t.her,0,tick);
        for (int j=0;j<sound.hits;++j) {
            const auto* name=sound.starts[j].name;
            if (!std::strcmp(name,"ub_horn")) { CHECK(std::fabs(left-(horn ? 2 : 4))<.04f); ++horn; }
            if (!std::strcmp(name,"ub_brake")) { CHECK(std::fabs(left-2.5f)<.04f); ++brake; }
            if (!std::strcmp(name,"ub_hit")) ++hit;
        }
    }
    CHECK(order==4 && horn==2 && brake==1 && hit==1 && t.down);
    for (float h:{.2f,4.f,22.1f}) {
        Travel empty=layout;
        empty.hour=h; empty.clock=offset(l)+4*kEvery-1; empty.room=platform(l);
        empty.her={r.x+x,r.y-.8f,r.z}; empty.step(0);
        CHECK(empty.due(l,x)<0 && !Draft(empty,l).wind && !Draft(empty,l).glow);
        const Warning none(empty.coming);
        CHECK(!none.rail && !none.wind && !none.glow && !none.rumble);
    }
    Travel last=layout;
    last.hour=21.99f; last.clock=offset(l)+4*kEvery-1; last.step(0);
    CHECK(last.due(l,x)>0);
    last.hour=22.05f; last.clock+=12; last.step(0);
    CHECK(last.now(l).there);
    last.clock+=49; last.hour=22.31f; last.step(0);
    CHECK(last.due(l,x)<0 && !Draft(last,l).wind);
}
static void witnesses(Travel t) {
    Folk f;
    t.room=High; t.clock=offset(2)+100*kEvery-7; t.hour=8.2f; t.rate=0;
    t.her={0,-.81f,kHighTrack};
    int whistles=0, reply=0, most=0;
    for (int i=0;i<390;++i) {
        if (i==57) t.her={0,0,kHighEdge+1.2f};
        t.step(tick);
        Visit v; v.room=High; v.clock=t.clock; v.travel=&t; v.lara={t.her.x,t.her.y,t.her.z};
        f.step(v);
        int turned=0;
        for (const auto& q:f.people)
            if ((q.now.flags&PersonLooks) && std::fabs(q.now.look[1]-(t.her.y+1.19f))<.005f) ++turned;
        if (i<45) most=(std::max)(most,turned);
        if (i==330) CHECK(turned>=3);
        if (i==380) CHECK(!turned);
        for (const auto& q:f.cues) {
            if (q.sound && !std::strcmp(q.sound,"whistle_guard")) ++whistles;
            if (q.strip && (!std::strcmp(q.strip,"ub_back") || !std::strcmp(q.strip,"ub_book"))) ++reply;
        }
    }
    CHECK(most>=3 && whistles==1 && reply==1);
    std::printf("turned %d, whistles %d, replies %d\n",most,whistles,reply);
}
static void cost(Travel t) {
    Platform p; Folk f; Sound s;
    t.room=Deep; t.clock=4; t.hour=8.2f; t.her={0,-17.8f,10.1f}; t.step(0);
    Visit v; v.room=Deep; v.clock=t.clock; v.travel=&t; v.lara={0,-17.8f,10.1f};
    f.step(v);
    p.prepare(t,1,&f);
    const auto start=std::chrono::steady_clock::now();
    for (int i=0;i<600;++i) {
        t.clock=3.8+i*.001;
        p.prepare(t,1,&f);
        s.step(t,1,t.her,0,tick,&f);
    }
    std::printf("rush %zu people, %zu cards, picture preparation + sound mean %.4f ms\n",
        f.people.size(),p.cards.size(),std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()/600);
}
int main() {
    Travel t;
    std::ifstream in("test/deep_marks.txt");
    int room; float x,y,z,a; std::string name;
    while (in>>room>>name>>x>>y>>z>>a)
        if (room>=South && room<kRooms) t.layout[room].read(name.c_str(),{x,y,z},a);
    for (int k=South;k<kRooms;++k) CHECK(t.layout[k].finish(k==Back ? 2 : 3));
    for (int l=0;l<kLines;++l) for (float at:{-30.f,-15.f,0.f,15.f,30.f}) schedule(t,l,at);
    witnesses(t);
    cost(t);
    std::printf("%d lines x 5 places, %d failures\n",kLines,failed);
    return failed ? 1 : 0;
}
