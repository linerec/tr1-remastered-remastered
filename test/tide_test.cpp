// The brass bolt, the town clock, the two rooms and the last few yards of sand.
#define NOMINMAX
#include "../src/tide_tables.h"
#include "../src/tide_floats.h"
#include "../src/city_steps.h"
#include "../src/city_wild_water.h"
#include "../src/boat_sim.h"
#include <cassert>
#include <cstdio>
#include <vector>
using namespace trmod;
void calendar() {
    int highs=0,lows=0,hi=-1,lo=-1,twice=0,marked=0;
    double previous=-1,sum=0;
    float top=-10,bottom=10;
    for (int d=0;d<365;++d) {
        const tide::Page page(d);
        tide::Turn actual[5];
        assert(page.count==tide::turns(d,actual));
        int high=0;
        for (int i=0;i<page.count;++i) {
            const auto r=page.row[i];
            const auto next=tide::next(d,(r.minute-.25f)/60);
            assert(next.minute==r.minute && next.high==r.high && next.metres==r.metres);
            assert(r.minute==int(actual[i].hour*60+.5));
            assert(fabsf(r.metres-tide::printed(tide::level(d,r.minute/60.)))<.002f);
            if (r.metres>top) { top=r.metres; hi=d; }
            if (r.metres<bottom) { bottom=r.metres; lo=d; }
            marked+=r.metres<.25f;
            if (!r.high) { ++lows; continue; }
            const double t=d*1440.+r.minute;
            if (previous>=0) sum+=t-previous;
            previous=t; ++high; ++highs;
        }
        twice+=high==2;
        assert(high>=1 && high<=3);
    }
    const double period=sum/(highs-1);
    printf("%d highs (%d days with two), %d lows, mean %.3f minutes. Above datum %.4f on %d, %.4f on %d. %d pencil marks.\n",
        highs,twice,lows,period,bottom,lo,top,hi,marked);
    fflush(stdout);
    assert(twice>=325 && fabs(period-745)<3 && bottom>.18f && bottom<.23f && top>2.72f && top<2.8f);
    assert(lo==39 && (hi==259 || hi==260));
    for (int d:{82,96,258}) {
        int peak=d;
        for (int i=d-2;i<=d+4;++i) if (tide::springs(i)>tide::springs(peak)) peak=i;
        printf("moon day %d, springs +%d, strength %.2f\n",d,peak-d,tide::springs(peak));
        fflush(stdout);
        assert(peak>=d && peak<=d+3 && tide::springs(peak)>tide::springs(d+7));
    }
}
void grid() {
    std::vector<uint8_t> rooms(254*tr1::ROOM_STRIDE),cells(50*tr1::SECTOR_STRIDE,17);
    for (int i=0;i<2;++i) {
        auto* r=rooms.data()+(i?179:253)*tr1::ROOM_STRIDE;
        r[tr1::ROOM_FLAGS]=uint8_t(i);
        *reinterpret_cast<int16_t*>(r+tr1::ROOM_NX)=*reinterpret_cast<int16_t*>(r+tr1::ROOM_NZ)=5;
        *reinterpret_cast<uint8_t**>(r+tr1::ROOM_SECTORS)=cells.data()+i*25*tr1::SECTOR_STRIDE;
    }
    const auto original=cells;
    auto& g=city::wild::poolGrid;
    float error=0;
    for (int i=-2000;i<=550;++i) {
        tide::manual=i*.001f; tide::tick(39,7);
        const float sea=tide::water(369,44);
        int32_t y=5120;
        assert(g.begin(rooms.data(),254,2560,y,2560,tide::surface(369*1024,44*1024),7100));
        assert(g.count==18 && g.bottom==7100-g.line);
        y=1;
        g.end();
        assert(original==cells && !g.count);
        error=(std::max)(error,fabsf(2560-y-sea));
        assert(tide::water(460,212)==-2560 && tide::water(369,112)==sea);
    }
    assert(error<=1.501f);
    printf("2551 levels, maximum surface error %.3f units\n",error);
    for (int i=-8100;i<16000;++i) {
        const float v=i*.01f;
        assert(fabsf(tide::share(360,v)-tide::share(360,v+.01f))<.00034f);
    }
    int32_t y=5560;
    int status=0;
    for (float h:{.5f,-1.95f,.5f}) {
        tide::current=h;
        y=tide::restored(369*1024,44*1024,-3000,y,status);
        status=y==5560 ? 0 : 2;
        assert(y==(h>0 ? tide::surface(369*1024,44*1024)+1 : 5560));
    }
    assert(tide::restored(369*1024,44*1024,-3000,5250,1)==5250);
    assert(tide::restored(369*1024,44*1024,-3000,5650,1)==5429);
    struct Bar { float at(float,float) const { return -3330; } };
    tide::sound(Bar{});
    assert(tide::rise(0)==217);
    tide::current=-1.99f;
    assert(fabsf(tide::built+tide::rise(0)-434*tide::moorings[0].keel+3330)<.01f);
    tide::manual=tide::byTable; tide::tick(39,7);
    assert(tide::now()==tide::level(39,7));
    tide::enabled=false; tide::tick(39,7); assert(!tide::now());
    tide::enabled=true;
}
struct Bay:boat::Lake {
    boat::Water at(float,float) override {
        boat::Water w;
        w.height=tide::now(); w.bed=-.5f; w.depth=w.height-w.bed; w.sand=true;
        return w;
    }
    bool wall(float,float,float,float&,float&) override { return false; }
};
void beach_test() {
    Bay bay;
    boat::Hull hull;
    tide::current=.5f;
    boat::place(hull,bay,0,0,0);
    for (float h:{.5f,0.f,-.7f,-1.25f,-1.99f}) {
        tide::current=h;
        const auto depth=[](float u) {
            const float ground=-2100-42*(u-330)+38*sinf(u*.77f);
            return tide::water(u,44)-ground;
        };
        for (float target:{-48.f,30.f,70.f,460.f}) {
            const float u=city::water_edge(330,target,depth);
            assert(fabsf(depth(u)-target)<.1f);
        }
        boat::step(hull,bay,0,0);
        if (h<-.5f) assert(hull.sand && hull.roll>.2f && fabsf(hull.y+.18f)<.001f);
    }
    tide::current=.5f; boat::step(hull,bay,1,0);
    assert(!hull.sand && hull.speed>0 && hull.y>.49f);
    puts("five shores, dry bilge and refloat passed");
}
static void swimmer() {
    for (int hz:{30,60,120}) {
        city::Buoyancy sea;
        const float dt=1.f/hz,cap=.89f*434*dt;
        float y=0;
        for (int i=0;i<hz;++i) {
            const float step=sea.step(80-y,dt,cap);
            assert(step>=0 && step<=cap);
            y+=step;
        }
        assert(std::abs(y-80)<.01f && sea.step(10,0,cap)==0);
        for (int i=0;i<hz;++i) {
            y+=sea.step(80+(i%2 ? 3.f : -3.f)-y,dt,cap);
            assert(std::abs(y-80)<.65f);
        }
    }
}
int main() { calendar(); grid(); beach_test(); swimmer(); }
