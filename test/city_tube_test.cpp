// cl /std:c++17 /O2 /W4 /EHsc /Isrc test/city_tube_test.cpp src/city_tube.cpp src/city_deep.cpp
#include "city_tube.h"
#include <cstdio>
#include <cstdlib>
#include <chrono>

namespace trmod { namespace city { namespace deep {
float car_sink(float) { return 0; } // the platform illusion is not part of this walk
} } }
using namespace trmod::city::deep;
#define CHECK(x) do { if (!(x)) { printf("FAIL %d %s\n",__LINE__,#x); std::exit(1); } } while (0)

int main() {
    Travel t;
    t.hour=9; t.rate=0;
    std::vector<Put> pieces;
    pieces.reserve(128);
    CHECK(tube_number("kt_gate")==0 && tube_number("kt_3")==3);
    for (int n=1;n<=5;++n) for (int b=0;b<2;++b) {
        const int l=2*(n-1)+3*b;
        const double departure=offset(l)+kGo+100*kEvery, middle=departure+.5*stops[n-1].seconds;
        CHECK(stretch(l)==n-1);
        CHECK(std::fabs(run(onward(l),departure+stops[n-1].seconds).phase-kStop)<.001);
        for (float x:{-32.f,0.f,32.f}) {
            const double arrival=middle+((b ? -x : x)-kCar*2)/13.6;
            for (float warning:{kSing,kWind,kGleam}) {
                t.clock=arrival-warning; t.step(0);
                CHECK(std::fabs(tube_seconds(t,n,b,x)-warning)<.001f);
            }
            t.clock=arrival; t.step(0);
            const auto q=in_tunnel(t,n,b);
            CHECK(q.there && q.line==l && !q.empty && std::fabs(q.x-x)<.001f);
            CHECK(std::fabs(q.x-q.rear-Travel::ahead_of(l)*kCars*kCar)<.001f);
            CHECK(q.speed*Travel::ahead_of(l)>=13.6f && q.z==(b ? -19.f : -9.f));
            t.step(.1f);
            CHECK(std::fabs(in_tunnel(t,n,b).x-x-q.speed*.1f)<.001f);
            CHECK(std::fabs(tube_seconds(t,n,b,x)-95.9f)<.001f);
        }
        t.clock=middle; t.step(0);
        pieces.clear(); dress_tube(t,n,{},pieces);
        int bodies=0, leaves=0, cabs=0;
        for (const Put& p:pieces) if (p.step.x*Travel::ahead_of(l)>0) {
            bodies+=!strcmp(p.name,"kd_car"); leaves+=!strncmp(p.name,"kd_leaf",7); cabs+=!strcmp(p.name,"kd_front");
        }
        CHECK(bodies==4 && leaves==32 && cabs==2);
        for (float h:{22.f,23.8f,5.49f}) {
            t.hour=h;
            CHECK(!in_tunnel(t,n,b).there && !std::isfinite(tube_seconds(t,n,b,0)));
        }
        t.hour=9;
    }
    t.hour=23.999f; t.step(0); t.hour=0; t.step(.01f);
    CHECK(t.midnight==0);
    t.step(31);
    const auto night=in_tunnel(t,1,0);
    CHECK(night.empty && night.there && night.speed<5 && !in_tunnel(t,1,1).there && !in_tunnel(t,2,0).there);
    t.step(80);
    CHECK(!in_tunnel(t,1,0).there);
    TubeShelf s;
    CHECK(!strcmp(s.take("tr_lock"),"tr_locked") && !s.cabin);
    CHECK(!s.take("tr_find2") && !s.take("tr_find3"));
    CHECK(s.take("tr_key") && s.take("tr_lock") && s.take("tr_points"));
    for (const char* name:{"tr_find1","tr_find2","tr_find3","tr_find4","tr_find5"})
        CHECK(s.take(name) && !s.offers(name) && !s.take(name));
    CHECK(s.finds==31);
    t.hour=10; t.midnight=-1; t.step(0);
    const auto start=std::chrono::steady_clock::now();
    size_t count=0;
    for (int j=0;j<30000;++j) {
        t.step(1.f/30); pieces.clear(); dress_tube(t,2,s,pieces);
        CHECK(pieces.capacity()==128);
        count+=pieces.size();
    }
    const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    printf("PASS 10 runs, warnings, four cars, night, midnight and finds. %zu pieces over 30000 ticks, %.6f ms/tick.\n",count,ms/30000);
}
