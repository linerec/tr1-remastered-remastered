// Standalone, with a spread of gaits instead of people.trp.
#include "../src/city_deep_folk.h"
#include "../src/city_crowd.h"
#include <algorithm>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <new>
#include <map>
#include <set>
#include <vector>

static size_t allocatedCount = 0;
void* operator new(size_t n) {
    ++allocatedCount;
    if (auto p = std::malloc(n ? n : 1)) return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, size_t) noexcept { std::free(p); }
namespace trmod { namespace city {
unsigned people_look(const char*, uint32_t k) { return k%32767; }
uint16_t people_wears(unsigned, uint32_t k) { return uint16_t(k); }
float people_pace(unsigned look, Act act, Manner, uint8_t) {
    return act==ActWalk ? 1.22f+.011f*(look%29) : 0.f;
}
} }
using namespace trmod::city;
using namespace trmod::city::deep;

namespace {
using Clock = std::chrono::steady_clock;
float sq(float x) { return x*x; }
#include "../src/city_deep_marks.h"
// Independent distance check on the PRSM envelopes and PLAT strips.
// A moving car replaces the track blocker. A seat supports its own
// sitter. Neither exemption applies to bystanders.
struct Audit {
    struct Cell { std::vector<int> wall,deck; };
    Cell grid[3][34*34];
    int samples=0, faults=0, heights=0, doors=0, belts=0, seats=0;
    int bad[2000]={};
    static int index(float x) { return (std::max)(0,(std::min)(33,int(.5f*x+17))); }
    Audit() {
        auto fill=[&](int site,float x,float z,float w,float d,int k,bool prism) {
            for (int a=index(x-w);a<=index(x+w);++a) for (int b=index(z-d);b<=index(z+d);++b) {
                auto& c=grid[site][a+b*34];
                (prism ? c.wall : c.deck).push_back(k);
            }
        };
        for (const Block& b:blocks)
            fill(int(b.site),b.x,b.z,std::fabs(b.u*b.w)+std::fabs(b.v*b.d)+.2f,
                 std::fabs(b.u*b.d)+std::fabs(b.v*b.w)+.2f,int(&b-blocks),true);
        for (const Deck& d:decks)
            fill(int(d.site),d.x+d.u*d.length/2,d.z+d.v*d.length/2,std::fabs(d.u*d.length)/2+d.width+.1f,
                 std::fabs(d.v*d.length)/2+d.width+.1f,int(&d-decks),false);
    }
    void check(const Visit& v,const Folk& f) {
        for (auto& a:f.trace) {
            ++samples;
            Point p=a.p;
            int site=v.room==Ride ? 2 : v.room==High ? 1 : 0;
            bool on=a.line>=0;
            const int line=on ? a.line : a.trainLine;
            const float trackZ=line==2 ? kHighTrack : line ? -kTrack : kTrack;
            const float gap=std::fabs(p.z-trackZ);
            if (a.threshold) {
                ++doors;
                if (gap<1.85f && gap>1.05f) {
                    auto q=train(line,v.clock,v.hour);
                    float doorX=100;
                    for (int i=0;i<4;++i)
                        doorX=(std::min)(doorX,std::fabs(std::fabs(p.x-car(i)-q.x)-kDoor));
                    if (q.door<.9f || doorX>.59f) {
                        if (++bad[1999]<4) printf("door %.3f line %d %.2f %.2f door %.2f open %.2f\n",v.clock,line,p.x,p.z,doorX,q.door);
                        ++faults;
                    }
                }
            }
            if (on && v.room!=Ride) {
                const auto q=train(line,v.clock,v.hour);
                float x=p.x-q.x;
                for (int i=0;i<4;++i) if (std::fabs(x-car(i))<7.8f) p.x=x-car(i);
                p.z+=kRideMiddle-trackZ;
                p.y-=(line==2 ? 0 : kFloor)+kCarFloor;
                site=2;
            }
            const auto& c=grid[site][index(p.x)+34*index(p.z)];
            if (a.chair) ++seats;
            for (int i:c.wall) {
                const auto& b=blocks[i];
                if (b.high<=p.y+.012f || b.low>=p.y+1.72f) continue;
                if (a.threshold && gap<1.88f && b.w>30 && std::fabs(b.z-trackZ)<2) continue;
                float x=p.x-b.x,z=p.z-b.z;
                float u=std::fabs(x*b.u+z*b.v)-b.w,w=std::fabs(z*b.u-x*b.v)-b.d;
                if (sq((std::max)(0.f,u))+sq((std::max)(0.f,w))>=.16f*.16f) continue;
                if (a.chair && b.high-p.y<1.2f && u<0 && (w<0 || (site==2 && w<.16f))) continue;
                if (++bad[i]==1) printf("hit %d t %.2f position %.3f %.3f %.3f seat %d belt %d\n",i,v.clock,p.x,p.y,p.z,int(a.chair),int(a.belt));
                ++faults;
            }
            float dy=100;
            for (int i:c.deck) {
                const auto& d=decks[i];
                float x=p.x-d.x,z=p.z-d.z,along=x*d.u+z*d.v;
                if (std::fabs(z*d.u-x*d.v)>d.width+.002f || along<-.002f || along>d.length+.002f) continue;
                dy=(std::min)(dy,std::fabs(p.y-d.y-d.rise*along));
            }
            if (a.belt) {
                ++belts;
                float phase=float(std::fmod(v.clock*kStairPace,.4));
                float x=kStairFoot+(a.ascending ? phase : .4f-phase);
                x+=.4f*std::round((p.x-x)/.4f);
                dy=std::fabs(p.y-kFloor*clamp((kStairTop-x)/29.4f));
            } else if (a.threshold && gap<=1.8f) dy=std::fabs(p.y-(line==2 ? 0 : kFloor)-(gap<1.55f ? kCarFloor : 0));
            if (dy>.02f && !a.ladder) {
                if (++heights<9) printf("floor t %.2f xyz %.3f %.3f %.3f dy %.3f\n",v.clock,p.x,p.y,p.z,dy);
            }
        }
    }
    void report() const {
        printf("Samples %d, chairs %d, belt %d, thresholds %d. PRSM/door %d PLAT %d\n",samples,seats,belts,doors,faults,heights);
        for (int i=0;i<2000;++i) if (bad[i]) printf("%d=%d ",i,bad[i]);
        puts("");
    }
};
static Audit audit;
struct Run { int tick = -1, n = 0;
    int step(int i) { n = tick==i-1 ? n+1 : 1; tick=i; return n; }
};
void flow(Room room, int frames) {
    Visit v;
    v.room=room;
    Folk f;
    std::map<uint64_t,Run> pair, stopped;
    int longest=0, still=0, slips=0, strides=0, contacts=0, jumps=0;
    int slipAct[256]={}, big[256]={};
    float worst=0;
    Point where, stuck;
    std::vector<double> ms;
    const auto* allocated = f.people.data();
    int few=1000,many=0, count=0;
    std::set<std::string> seen;
    for (int i=0;i<frames;++i) {
        v.clock=i/30.;
        v.lara = room==Hall ? Point{8,0,9.26f} : Point{-15,0,-8};
        const size_t prior = allocatedCount;
        const auto t = Clock::now();
        f.step(v);
        const double spent = std::chrono::duration<double,std::milli>(Clock::now()-t).count();
        assert(allocatedCount==prior);
        if (i>5) ms.push_back(spent);
        audit.check(v,f);
        assert(f.people.data()==allocated && f.trace.size()==f.people.size());
        for (auto b : f.scene) if (b) seen.insert(b);
        few=(std::min)(few,int(f.people.size())); many=(std::max)(many,int(f.people.size()));
        count+=int(f.people.size());
        int heads[128*64], next[980];
        std::memset(heads,-1,sizeof heads);
        for (int j=0;j<int(f.trace.size());++j) {
            const Trace& a = f.trace[j];
            const Person& q = f.people[j];
            const Point p = a.p;
            assert(std::isfinite(p.x+p.y+p.z+q.now.yaw) && q.now.act<kActs);
            const float d = std::sqrt(sq(q.now.p[0]-q.was.p[0]-a.carried)+sq(q.now.p[2]-q.was.p[2]));
            if (a.flow && d<.002f && stopped[a.id].step(i)>still) { ++still; stuck=p; }
            if (d>.004f) {
                ++strides;
                if (std::fabs(q.now.walked-q.was.walked-d)>.003f) { ++slips; ++slipAct[q.now.act]; }
                if (d>.16f) {
                    if (big[q.now.act]<3 ) printf("jump %d %.2f act %d at %.2f %.2f %.2f from %.2f %.2f carry %.2f\n",i,d,q.now.act,p.x,p.y,p.z,q.was.p[0],q.was.p[2],a.carried);
                    ++big[q.now.act]; ++jumps;
                }
            }
            const int x=int(p.x+255.5f), z=int(p.z+255.5f);
            for (int h=0;h<4;++h) {
                const int cell=((x+(h&1))&127)+128*((z+(h>>1))&63);
                for (int k=heads[cell]; k>=0; k=next[k]) {
                    const Trace& b=f.trace[k];
                    if (std::fabs(b.p.y-p.y)>1.35f || sq(p.x-b.p.x)+sq(p.z-b.p.z)>.46f*.46f) continue;
                    namespace crowd=trmod::crowd;
                    const float gap=crowd::gap(crowd::grown(p.x*434,p.z*434,q.now.yaw),
                        crowd::grown(b.p.x*434,b.p.z*434,f.people[k].now.yaw)).d/434;
                    if (gap>=0) continue;
                    if (++contacts<8) printf("contact %d at %.2f %.2f %.2f vs %.2f %.2f %.2f\n",i,p.x,p.y,p.z,b.p.x,b.p.y,b.p.z);
                    worst=(std::min)(worst,gap);
                    const uint64_t id=(uint64_t((std::min)(a.id,b.id))<<32)|(std::max)(a.id,b.id);
                    const int span=pair[id].step(i);
                    if (span>longest) { longest=span; where=p; }
                }
            }
            const int cell=(int(p.x+256)&127)+128*(int(p.z+256)&63);
            next[j]=heads[cell]; heads[cell]=j;
        }
    }
    double mean=0;
    for (double t : ms) mean+=t;
    std::sort(ms.begin(),ms.end());
    printf("%s %d ticks, %d..%d mean %.1f people, %zu scenes. ms mean %.4f median %.4f p95 %.4f max %.4f\n",
        kName[room],frames,few,many,double(count)/frames,seen.size(),mean/ms.size(),ms[ms.size()/2],ms[ms.size()*95/100],ms.back());
    printf("ticks over .35 ms %zu, allocations in step 0\n",size_t(std::count_if(ms.begin(),ms.end(),[](double a){ return a>.35; })));
    printf("contacts %d worst %.3f m longest %d ticks at %.2f %.2f %.2f. stopped %d at %.2f %.2f %.2f. stride error %d/%d (%.4f%%) large moves %d\n",
           contacts,worst,longest,where.x,where.y,where.z,still,stuck.x,stuck.y,stuck.z,slips,strides,100.*slips/strides,jumps);
    for (int i=0;i<256;++i) if (slipAct[i]||big[i]) printf("act %d slips %d big %d\n",i,slipAct[i],big[i]);
    assert(many==(room==Hall ? 980 : 140));
    assert(!slips);
}
}
int main() {
    Folk f,g;
    Visit v;
    v.clock=31;
    f.step(v); g.step(v);
    assert(f.people.size()==980 && f.people.size()==g.people.size());
    for (size_t j=0;j<f.trace.size();++j) {
        assert(f.trace[j].id==g.trace[j].id && f.trace[j].p.x==g.trace[j].p.x);
    }
    v.weekday=0; f.step(v); assert(f.people.size()==324);
    v.weekday=1;
    for (float hour : {8.f,9.25f,12.f,17.25f,18.75f}) {
        v.hour=hour;
        f.step(v);
        assert(f.people.size()==(hour==12 ? 324 : 980));
        v.room=High; f.step(v); assert(f.people.size()==(hour==12 ? 46 : 140));
        v.room=Hall;
    }
    v.hour=8.2f; v.room=Ride; f.step(v); assert(f.people.size()==44);
    v.room=Deep; v.hour=21+58/60.f; f.step(v); assert(f.scene[2]);
    v.hour=22; f.step(v); assert(f.people.size()==6 && f.night.lattice==1);
    v.hour=1; f.step(v); assert(f.people.empty());
    v.hour=5.5f; f.step(v); assert(!f.people.empty() && f.night.lattice==0);
    for (Room room : {High,Hall}) {
        v.room=room; v.hour=0; v.midnight=0; v.outside=false; f.step(v);
        assert(f.people.empty() && !f.night.train.there);
        v.outside=true;
        int feet=0,bell=0;
        for (int i=0;i<104*30;++i) {
            v.clock=i/30.; v.midnight=float(v.clock); f.step(v);
            assert(f.people.empty() && f.night.train.there && f.night.line==(room==High ? 2 : 1));
            for (auto a : f.cues) { if (std::strcmp(a.sound,"df_bell")==0) ++bell; else ++feet; }
        }
        assert(feet==kFeet && bell==1);
    }
    v = {};
    std::set<std::string> events, stories;
    std::map<std::string,Visit> sample;
    std::map<std::string,int> stages;
    for (int i=0;i<1200;++i) {
        v.hour=6+(i%16)*.98f;
        v.clock=24+i*48.;
        f.step(v);
        audit.check(v,f);
        for (int j=0;j<3;++j) if (auto name=f.scene[j]) {
            events.insert(name);
            if (v.hour<21.65f) { sample[name]=v; stages[name]=j; }
        }
        for (auto& a:f.trace) if (a.story) stories.insert(a.story);
    }
    for (float start : {2410.f,2560.f,2860.f,3060.f,3490.f}) {
        v.hour=21+start/3600; f.step(v);
        audit.check(v,f);
        for (auto name:f.scene) if (name) events.insert(name);
    }
    printf("distinct scenes %zu, stories %zu. Night, repeatability and population checks passed.\n",events.size(),stories.size());
    assert(events.size()==36 && stories.size()>=70);
    // Replay a complete occurrence of each bill, including entrance and exit.
    std::set<std::string> replay;
    for (const auto& item:sample) {
        v=item.second;
        int bay=stages[item.first];
        const double duration=bay==2 ? 96 : 48, offset=bay==0 ? 22 : 0;
        double begin=std::floor((v.clock+offset)/duration)*duration-offset;
        for (int j=0;j<int(duration*30);++j) {
            v.clock=begin+j/30.;
            f.step(v); audit.check(v,f);
            if (f.scene[bay]) replay.insert(f.scene[bay]);
        }
    }
    for (int start : {2400,2550,2850,3050,3480}) {
        v={};
        for (int j=0;j<78*30;++j) {
            v.hour=21+(start+j/30.f)/3600;
            v.clock=start+j/30.;
            f.step(v); audit.check(v,f);
            for (auto name:f.scene) if (name) replay.insert(name);
        }
    }
    printf("Replayed %zu bills at 30 Hz.\n",replay.size());
    assert(replay.size()==36);
    v={}; v.clock=30;
    f.step(v);
    const float o[]={100,400,1000}, along[]={0,1};
    Frame frame; frame.house(Hall,o,along);
    g.step(v,frame);
    for (size_t j=0;j<g.trace.size();++j) {
        auto a=g.trace[j].p;
        const auto& p=g.people[j].now;
        assert(std::fabs(p.p[0]-(100+434*(a.z-31.35f)))<.01f);
        assert(std::fabs(p.p[1]-(400+434*a.y))<.01f);
        assert(std::fabs(p.p[2]-(1000+434*a.x))<.01f);
    }
    v.clock=13; f.step(v);
    v.clock=14; g.step(v);
    int same=0;
    for (auto& p:f.trace) if(p.line==0) for (auto& q:g.trace) if(q.id==p.id && p.serial==q.serial) ++same;
    assert(same>=24);
    flow(Hall,30*600); flow(High,30*600);
    // Follow the reversing centre flight and its combs on the evening peak.
    v={}; v.hour=17.5f;
    for (int i=0;i<30*120;++i) {
        v.clock=i/30.;
        float x=-14.7f+.72f*float(std::fmod(v.clock,40.));
        v.lara={x,(x-14.7f)*17/29.4f,0};
        f.step(v); audit.check(v,f);
    }
    audit.report();
    assert(!audit.faults && !audit.heights);
}
