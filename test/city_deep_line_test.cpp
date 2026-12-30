// cl /std:c++17 /O2 /EHsc /Isrc test/city_deep_line_test.cpp src/city_deep.cpp src/city_deep_folk.cpp
// Optional text rows from RoomKit. Room index, name, three metres and turn in degrees.
#include "city_deep.h"
#include "city_deep_folk.h"
#include "city_under.h"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <set>
#include <string>
#include <cstdlib>
#include <cstring>
namespace trmod { namespace city {
unsigned people_look(const char*, uint32_t k) { return k%32767; }
uint16_t people_wears(unsigned, uint32_t k) { return uint16_t(k); }
float people_pace(unsigned, Act, Manner, uint8_t) { return 1.35f; }
} }
using namespace trmod::city::deep;
#define CHECK(e) do { if (!(e)) { std::printf("FAIL %d %s\n",__LINE__,#e); std::exit(1); } } while (0)
constexpr float tick=1.f/30;
static void advance(Travel& t,float dz=0) {
    t.her.z+=dz;
    const double before=t.clock;
    t.step(tick);
    CHECK(std::fabs(t.clock-before-tick)<.00001);
    if (t.cut.room>=0) { t.room=t.cut.room; t.her=t.cut.to; }
    else { t.her.x+=t.carried.x; t.her.z+=t.carried.z; t.her.y+=t.carried.y; }
}
static void crowd(Folk& f, const Travel& t) {
    Visit v;
    v.travel=&t; v.room=Room(t.room); v.line=t.line; v.coach=t.ahead; v.serial=t.serial;
    v.clock=t.clock; v.hour=t.hour;
    f.step(v);
}
static std::set<unsigned> passengers(Folk& f, const Travel& t) {
    crowd(f,t);
    std::set<unsigned> ids;
    for (const auto& m:f.trace) if (m.line==t.line && m.serial==t.serial) {
        if (t.tunnel || std::fabs(m.p.x-t.rail(t.line).p.x-t.now(t.line).x-car(t.ahead)*t.ahead_of(t.line))<7.7f)
            CHECK(ids.insert(m.id).second);
    }
    CHECK(ids.size()>=4);
    return ids;
}
static void trip(Travel t,Folk& f,int l,int coach,bool timed) {
    t.room=platform(l); t.clock=offset(l)+96*10+18; t.hour=8.2f; t.rate=0;
    const auto& r=t.rail(l);
    t.her={r.p.x+Travel::ahead_of(l)*(car(coach)+kDoor),r.p.y,r.p.z+r.side*2.22f};
    for (int i=0;i<31;++i) advance(t,-r.side*.053f);
    CHECK(t.aboard && t.line==l && t.ahead==coach);
    t.timed=timed;
    int minutes=0, changes=0;
    float dark=0;
    const bool outer=stretch(l)==5;
    const int id=t.serial;
    std::set<unsigned> leaving,inside;
    const double depart=offset(l)+96*10+kGo;
    for (int i=0;i<4200;++i) {
        advance(t);
        if (timed && !t.aboard) { CHECK(outer && t.room==platform(l) && !minutes && t.say); return; }
        CHECK(t.aboard);
        minutes+=t.minutes;
        if (t.dark>0 && !dark) CHECK(t.clock-depart>8 && t.clock-depart<12);
        dark=(std::max)(dark,t.dark);
        if (t.clock>=depart && leaving.empty()) leaving=passengers(f,t);
        if (t.tunnel) {
            float lamps=0,day=0; mood(t,Ride,1,lamps,day); CHECK(lamps==1);
            if (inside.empty() || t.minutes) {
                inside=passengers(f,t);
                if ((inside==leaving)!=(!t.minutes)) {
                    std::printf("line %d coach %d at %.3f, minutes %d, serial %d, leaving %zu onboard %zu\n",l,coach,t.clock,t.minutes,t.serial,leaving.size(),inside.size());
                    for (auto key:leaving) if (!inside.count(key)) std::printf("left %u\n",key);
                    for (auto key:inside) if (!leaving.count(key)) std::printf("new %u\n",key);
                }
                CHECK((inside==leaving)==(!t.minutes));
            }
        }
        if (t.cut.room>=0) ++changes;
        if (changes==2 && !t.now(t.line).speed) {
            CHECK(std::fabs(t.clock-depart-stops[stretch(l)].seconds)<.04);
            CHECK(!timed && t.line==onward(l) && t.room==platform(t.line));
            CHECK(t.serial==id+(outer?5:0));
            CHECK(minutes==(outer?40:0) && (dark>.99f)==outer);
            CHECK(passengers(f,t)==inside);
            for (int n=0;n<100;++n) advance(t);
            for (int n=0;n<80 && t.aboard;++n) advance(t,t.rail(t.line).side*.05f);
            CHECK(!t.aboard);
            return;
        }
    }
    CHECK(false);
}
int main(int argc,char** argv) {
    Travel t; Folk f;
    if (argc>1) {
        std::ifstream input(argv[1]);
        int room; std::string key; Spot p; float yaw;
        while (input>>room>>key>>p.x>>p.y>>p.z>>yaw) t.layout[room].read(key.c_str(),p,yaw);
        for (int i=South;i<kRooms;++i) CHECK(t.layout[i].finish(i==Back ? 2 : 3));
    } else {
        // The passenger paths are baked against these tracks (beds.py, TRACKS).
        constexpr float tracks[][2] = {{-5.85f,-46.85f},{-19.7f,-31.7f},{-34.05f,-10.65f},{-34.65f,-16.05f}};
        for (int i=South;i<=Dock;++i) for (int side=0;side<2;++side) {
            TrackBed& r=t.layout[i].rails[side];
            r.p.z=tracks[i-South][side]; r.side=side ? 1.f : -1.f;
        }
    }
    for (int l=0;l<kLines;++l) {
        for (int c=0;c<4;++c) trip(t,f,l,c,false);
        if (stretch(l)==5) trip(t,f,l,2,true);
    }
    std::puts("48 journeys, including both ends, plus 2 timed terminations. All manifests agree.");
    int counts[kLines]={},last[kLines]={},visits=0;
    for (int i=0;i<4320*30;++i) {
        t.hour=i/5400.f;
        advance(t);
        for (int l=0;l<kLines;++l) {
            const Train q=t.now(l);
            if (q.there && q.phase>=kStop && q.phase<kStop+tick) {
                if (last[l]) CHECK(std::abs(i-last[l]-2880)<=1);
                last[l]=i; ++counts[l]; ++visits;
                const auto after=run(onward(l),t.clock+kGo-kStop+stops[stretch(l)].seconds);
                CHECK(after.serial==q.serial+(stretch(l)==5?5:0));
                CHECK(std::fabs(q.phase-after.phase)<.001f);
            }
            if (q.speed>0 || !q.there) CHECK(!q.door);
        }
    }
    for (int n:counts) CHECK(n>=30 && n<=32);
    std::printf("24 h, %d arrivals, 12 tracks, 96 s apart\n",visits);
    for (int i=South;i<kRooms;++i) {
        Travel q=t;
        q.room=i; q.hour=8.02f; q.rate=0;
        auto start=std::chrono::steady_clock::now();
        size_t peak=0;
        std::set<std::string> events;
        std::vector<Put> props;
        for (int j=0;j<30*100;++j) {
            advance(q);
            crowd(f,q);
            props.clear(); dress(q,Room(i),props);
            for (auto event:f.scene) if (event) events.insert(event);
            peak=(std::max)(peak,f.trace.size());
            for (const auto& m:f.trace) for (int l=firstLine(i);l<lastLine(i);++l) {
                const auto& r=q.rail(l);
                if (std::fabs(m.p.y-r.p.y)>2.5f || std::fabs(m.p.z-r.p.z)>r.gap) continue;
                if (m.line!=l && !(m.threshold && q.now(l).door>.9f))
                    printf("station %d tick %d line %d person line %d at %.3f %.3f %.3f rail %.3f gap %.3f threshold %d door %.4f\n",i,j,l,m.line,m.p.x,m.p.y,m.p.z,r.p.z,r.gap,m.threshold,q.now(l).door);
                CHECK(m.line==l || (m.threshold && q.now(l).door>.9f));
            }
        }
        const double us=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count()/3000;
        std::printf("%s: peak %zu people, %zu events, %.1f us/tick with checks\n",kName[i],peak,events.size(),us);
        if (argc>1 && i!=Back) CHECK(events.size()==3);
        q.hour=0; q.midnight=25; advance(q); crowd(f,q); CHECK(f.people.empty());
    }
    return 0;
}
