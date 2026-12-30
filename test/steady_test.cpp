// Follow identities, never positions in the draw list. CITY_TRC adds the real
// beach, treads, citizen book and road network to the portable beach walk.
#define _CRT_SECURE_NO_WARNINGS
#include "beach_stage.inl"
#include "../src/city_sand.h"
#include "../src/city_citizens.h"
#include "../src/city_traffic.h"
#include "../src/wheels_bridge.inl"
#include <unordered_map>

using namespace trmod;
using namespace trmod::yearshow;
namespace {
city::File file;
traffic::Net net;
sand::Shore bank;
struct Slab { float a[3],b[3],half,thick; unsigned surface,pad[3]; };
std::vector<Slab> tiles[64][64];
int cell(float x) { return std::clamp(int(x/8192),0,63); }
void load(const char* path) {
    std::string why;
    std::wstring name(path,path+strlen(path));
    assert(file.load(name.c_str(),why) && net.bind(file,why));
    assert(walkbridge::bind(net,file));
    size_t n;
    bank.read(file);
    assert(bank.y);
    auto slab=file.get<Slab>("PLAT",n);
    for(size_t i=0;i<n;i++) {
        auto& p=slab[i];
        auto lo=[&](int j){return cell(std::min(p.a[j],p.b[j])-p.half);};
        auto hi=[&](int j){return cell(std::max(p.a[j],p.b[j])+p.half);};
        for(int u=lo(0);u<=hi(0);u++) for(int v=lo(2);v<=hi(2);v++) tiles[u][v].push_back(p);
    }
}
bool groundAt(float x,float down,float z,city::Ground& g) {
    const float bed=bank.at(x,z);
    int s=net.lies(x,z);
    bool sea=(s&7)==6;
    if(s==6 && bed>=city::kWater) s=4;
    const float y=net.height(x,z)-(s&8 ? 48.f : 0.f);
    g.height=(s&7)==6 || (s==4 && bed>=city::kWater) ? bed : y;
    const float up=down ? -down : sea ? 1500.f : y+450;
    bool deck=false,closed=false,let=false;
    for(auto& p:tiles[cell(x)][cell(z)]) {
        float dx=p.b[0]-p.a[0],dz=p.b[2]-p.a[2],l=dx*dx+dz*dz;
        float a=x-p.a[0],b=z-p.a[2],r=a*dz-b*dx,h=a*dx+b*dz;
        if(l<=0 || h<0 || h>l || r*r>l*p.half*p.half) continue;
        float top=p.a[1]+(p.b[1]-p.a[1])*(h/l);
        if(up<top-p.thick) continue;
        if(p.surface&1024) {
            if(closed || (deck && !let) || up>top+p.pad[0] || (let && top<g.height)) continue;
            let=true;
        } else if(p.surface&512) {
            if(up>std::min(p.a[1],p.b[1])+p.pad[0] || (closed && top<g.height)) continue;
            closed=true;
        } else if(closed || ((p.surface&256) ? up>top+3000 : top<g.height)) continue;
        deck=true;
        g.height=top;
    }
    if(!down && (sea ? (s&7)==6 && !deck : g.height<y)) g.height=y;
    return true;
}

bool verbose=false;
struct Sample { V3 p; float yaw,pace; int act,pose; };
struct Track {
    Sample last{};
    int seen=-2,turn=-1000,prior=-1000;
    float dx=0,dz=0;
};
struct Audit {
    int fps,frame=0;
    int steps=0,fast=0,flip=0,rise=0,veer=0,twice=0;
    float longest=0,highest=0,angle=0;
    std::unordered_map<unsigned,Track> all;
    explicit Audit(int hz):fps(hz) {}
    void see(unsigned id,Sample a) {
        Track& t=all[id];
        assert(std::isfinite(a.p.x+a.p.y+a.p.z+a.yaw));
        if(t.seen==frame) {
            ++twice;
            if(verbose) printf("duplicate %d %u\n",frame,id);
            return;
        }
        if(t.seen==frame-1) {
            ++steps;
            auto b=t.last;
            V3 d=a.p-b.p;
            float stride=strand::gap(a.p,b.p), dy=std::abs(d.y);
            float turn=std::abs(std::remainder(a.yaw-b.yaw,2*kPi));
            longest=std::max(stride,longest);
            highest=std::max(dy,highest);
            angle=std::max(turn,angle);
            bool speed=stride>std::max(a.pace,b.pace)*M_/fps+.10f;
            bool leap=dy> .9f*M_/fps+.10f;
            bool spin=turn>kPi*.5f;
            bool rapid=false;
            // Count sharp course changes (>60 degrees), including a reversal
            // after slowing through zero. Ignore sub-millimetre drift.
            if(stride>.5f) {
                if(d.x*t.dx+d.z*t.dz<.5f*stride && (t.dx || t.dz)) {
                    rapid=frame-t.prior<fps;
                    t.prior=t.turn;
                    t.turn=frame;
                }
                t.dx=d.x/stride; t.dz=d.z/stride;
            }
            fast+=speed; rise+=leap; flip+=spin; veer+=rapid;
            if(verbose && (speed||leap||spin||rapid))
                printf("! %d %u %d%d%d%d %d %d %d %d %.3f %.3f %.2f %.2f %.2f %.2f %.2f %d\n",
                    frame,id,speed,leap,spin,rapid,b.act,b.pose,a.act,a.pose,b.p.x/B,b.p.z/B,b.p.y,d.x,d.y,d.z,turn,fps);
        } else t=Track{};
        t.last=a; t.seen=frame;
    }
    int finish() {
        printf("%zu ids %d steps fast %d rise %d flip %d veer %d duplicate %d max CU %.3f %.3f deg %.2f\n",
            all.size(),steps,fast,rise,flip,veer,twice,longest,highest,angle*180/kPi);
        return fast+rise+flip+twice+veer;
    }
};
int coast(int hz,int day,float hour,float wind,int seconds) {
    Stage s;
    s.animals=true; s.day=day; s.wind=wind; s.warm=day==220?25.f:4.f;
    s.ex=347*B; s.ez=57*B;
    strand::donkey=1;
    Audit a(hz);
    beach::Crossing feet[64];
    printf("beach %d %d %.0f %.2f\n",hz,day,hour,wind);
    for(int f=0;f<hz*seconds;f++) {
        a.frame=f;
        // Appointments advance at 30 ticks/s even on a 60 Hz screen.
        float t=float(f*30/hz)/30;
        s.t=300.+double(f)/hz;
        s.hour=hour+(t-seconds*.333333f)/beach::hourSeconds;
        float u=347,v=57;
        if(t>=seconds/3.f && t<seconds*2/3.f) u+=std::min(7.f,.19f*seconds/3)*std::sin((t-seconds/3.f)*3*kPi/seconds);
        if(t>=seconds*2/3.f) v+=4*std::sin((t-seconds*2/3.f)*.345f);
        beach::step({u*B,strand::ground(u*B,v*B),v*B,0},feet);
        s.folk.clear();
        strand::show(s);
        for(size_t i=0;i<s.folk.size();i++) {
            auto& q=s.folk[i];
            assert(q.owner==((2ull<<32)|s.seeds[i]));
            auto& p=q.now;
            float pace=p.act==city::ActRun ? 3.f : p.beach==city::BeachAstride ? 1.2f :
                       p.beach==city::BeachCrawl || p.beach==city::BeachBreast ? 1.35f : 1.65f;
            a.see(s.seeds[i],{{p.p[0],p.p[1],p.p[2]},p.yaw,pace,p.act,p.beach});
        }
        for(int i=0;i<4 && s.day==220 && s.between(10.5f,17.f);i++) {
            auto& b=strand::report;
            for(int k=0,j=0;k<b.walls;k++) if(b.fence[k].half==318 && j++==i) {
                auto& q=b.fence[k];
                a.see(800000+i,{{q.x,q.y,q.z},q.yaw,.94f,-1,i});
            }
        }
    }
    if(hour==9 || (day==16 && hour==13)) {
        assert(a.all.count(9201) && a.all.count(9202) && a.all.count(9827));
        assert(a.longest>M_/hz);
    }
    if(day==220 && hour==13) {
        assert(a.all.size()>95 && a.all.count(922311) && a.all.count(198321));
        assert(a.all.count(800003) && a.all.count(551321));
    }
    return a.finish();
}
int town(const char* path) {
    citizens::Citizens book;
    std::wstring name(path,path+strlen(path));
    name=name.substr(0,name.find_last_of(L"/\\")+1)+L"citizens.dat";
    assert(book.load(name.c_str()));
    int bad=0;
    for(int u=64;u<512;u+=128) for(int v=64;v<512;v+=128) {
        walkers::Walkers people;
        traffic::Traffic cars;
        assert(cars.start(net) && people.start(net,{},&book));
        walkers::Scene street;
        traffic::Scene road;
        road.x=street.x=u*B; road.z=street.z=v*B;
        street.person=true;
        street.summer=true;
        Audit a(30),smooth(60);
        printf("town %d %d\n",u,v);
        for(int f=0;f<300;f++) {
            a.frame=f;
            road.hour=street.hour=13+f/5400.f;
            street.px=street.x+f*47; street.pz=street.z;
            street.pvx=47*30;
            cars.step(road);
            people.step(street,cars);
            for(int i=0;i<people.size();i++) {
                auto& w=people[i];
                if(w.doing==walkers::Away) continue;
                auto p=w.now;
                float pace=w.doing==walkers::Run ? 4.5f : w.doing==walkers::Hurry ? 3.f : 2.f;
                a.see(w.id,{{p.x,p.y,p.z},p.yaw,pace,w.doing,w.place});
                for(int j=0;j<2;j++) {
                    smooth.frame=2*f+j;
                    p=people.pose(i,(j+1)*.5f);
                    smooth.see(w.id,{{p.x,p.y,p.z},p.yaw,pace,w.doing,w.place});
                }
            }
        }
        bad+=a.finish();
        printf("town60 %d %d\n",u,v);
        bad+=smooth.finish();
    }
    return bad;
}
}
int main() {
    auto start=std::chrono::steady_clock::now();
    const char* path=getenv("CITY_TRC");
    if(path) { load(path); city::terrain=groundAt; city::source=&file; strand::loadStops(); }
    verbose=getenv("STEADY_LOG")!=nullptr;
    int bad=0;
    constexpr int seconds=120;
    for(int hz:{30,60}) for(int day:{220,16}) for(float hour:{9.f,13.f,18.f}) for(float wind:{.08f,.60f})
        bad+=coast(hz,day,hour,wind,seconds);
    if(path) bad+=town(path);
    printf("faults %d in %.2f s\n",bad,std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count());
    return bad!=0;
}
#include "stubs_fight.h"