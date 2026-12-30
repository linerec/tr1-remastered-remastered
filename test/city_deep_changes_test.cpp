// cl /std:c++17 /O2 /EHsc /Isrc test/city_deep_changes_test.cpp src/city_deep_folk.cpp
// city_deep_changes_test [MARKS.txt [LINE]]: three trains of every line, or of one. Nobody at its platform may come from nowhere, vanish or jump:
// people are first and last seen in a train or at a way to the street. In the crowd of Station Square (lines 0 and 1) somebody may be
// pushed aside at a gate. MARKS: room number, name, three metres, degrees; test/deep_marks.txt is what the builder last made.
#include "city_deep.h"
#include "city_deep_folk.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <string>
namespace trmod { namespace city {
unsigned people_look(const char*, uint32_t k) { return k%32767; }
uint16_t people_wears(unsigned, uint32_t k) { return uint16_t(k); }
float people_pace(unsigned, Act, Manner, uint8_t) { return 1.35f; }
} }
using namespace trmod::city::deep;
static int look(const char* marks, int l) {
    static Travel t;
    t=Travel();
    std::ifstream in(marks);
    if (!in) { std::printf("no %s\n",marks); return 2; }
    int room; std::string name; float x,y,z,degrees;
    while (in>>room>>name>>x>>y>>z>>degrees) if (room>=South && room<kRooms) t.layout[room].read(name.c_str(),{x,y,z},degrees);
    for (int k=South;k<kRooms;++k) if (!t.layout[k].finish(k==Back ? 2 : 3)) { std::printf("tracks of room %d\n",k); return 2; }
    t.room=platform(l); t.hour=8.2f; t.rate=0; t.clock=offset(l)+96*10-20; t.her={900,0,0};
    Spot out=t.layout[t.room].landing.p;
    if (t.room==Back) out={-17.8f,0,-1.69f};
    struct Seen { Point p; int tick; float fade; bool car; };
    std::map<unsigned,Seen> all;
    Folk f;
    int born=0, gone=0, wrong=0, jumps=0, walkers=0, dim=0;
    float most=0;
    const int ticks=30*96*3;
    const bool big=t.room>=Ride;
    for (int i=0;i<ticks;++i) {
        t.clock+=1./30; t.goes[l]=true; t.goes[l^1]=true;
        Visit v; v.travel=&t; v.room=Room(t.room); v.clock=t.clock; v.hour=t.hour;
        f.step(v);
        for (size_t j=0;j<f.trace.size();++j) {
            const auto& m=f.trace[j];
            if (m.trainLine!=l) continue;
            const auto& p=f.people[j].now;
            const float fade=float(p.signs/2)/127, far=std::hypot(m.p.x-out.x,m.p.z-out.z);
            const auto old=all.find(m.id);
            const bool car=m.line>=0;
            if (old==all.end() || old->second.tick<i-1) {
                if (i && !car && (big ? far>5.2f : fade<.8f)) { ++wrong; if (wrong<6) std::printf("from nowhere: %u at %.1f %.1f %.1f, phase %.1f\n",m.id,m.p.x,m.p.y,m.p.z,t.now(l).phase); }
                born+=i>0 && !car;
            } else {
                const float d=std::hypot(m.p.x-old->second.p.x,m.p.z-old->second.p.z);
                if (!car && !old->second.car) { most=(std::max)(most,d); if (d>.125f) { ++jumps; if (jumps<6) std::printf("jump of %.2f m: %u from %.2f %.2f %.2f to %.2f %.2f %.2f, phase %.2f belt %d flow %d\n",d,m.id,old->second.p.x,old->second.p.y,old->second.p.z,m.p.x,m.p.y,m.p.z,t.now(l).phase,m.belt,m.flow); } }
            }
            if (big && fade>.05f && far>5.2f) ++dim;
            walkers+=!car && m.flow;
            all[m.id]={m.p,i,fade,car};
        }
        for (auto q=all.begin();q!=all.end();) {
            if (q->second.tick==i) { ++q; continue; }
            const auto& s=q->second;
            const float far=std::hypot(s.p.x-out.x,s.p.z-out.z);
            if (!s.car) { ++gone; if (big ? far>5.2f : s.fade<.8f) { ++wrong; if (wrong<6) std::printf("lost: %u at %.1f %.1f %.1f, phase %.1f\n",q->first,s.p.x,s.p.y,s.p.z,t.now(l).phase); } }
            q=all.erase(q);
        }
    }
    std::printf("line %2d: %d came, %d went, %.1f walking at a time, longest step %.3f m; from nowhere or lost %d, jumps %d, dim on the way %d\n",
                l,born,gone,double(walkers)/ticks,most,wrong,jumps,dim);
    return wrong || (l>1 && jumps) || most>1.3f || dim || born<20 || gone<20;
}
int main(int n, char** arg) {
    const char* marks=n>1 ? arg[1] : "test/deep_marks.txt";
    if (n>2) return look(marks,std::atoi(arg[2]));
    int bad=0;
    for (int l=0;l<kLines;++l) bad|=look(marks,l);
    std::printf("%s\n",bad ? "FAIL" : "ALL PASS");
    return bad;
}
