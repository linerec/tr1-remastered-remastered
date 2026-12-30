// Simulated 30 Hz swims, using the actual gates, collision and bottle.
#include "../src/dive_swim.h"
#include "../src/dive_book.h"
#include "../src/own_things.h"
#include "../src/rig.h"
#include <cassert>
#include <cstdio>
#include <set>
#include <queue>

using namespace trmod;
using namespace trmod::dive;
namespace {
struct Swimmer {
    Dive d;
    P p=local({X-10*metre,-2570,Z+8.2f*metre}), face{0,-1,0};
    account::Breath tank;
    int16_t air=1800;
    int ticks=0,low=1800;
    float metres=0;
    void wait(int frames) {
        for (int i=0;i<frames;++i) {
            ++ticks;
            d.step();
            const int before=air;
            --air;
            tank.assist(before,air,true);
            low=(std::min)(low,int(air));
            assert(air>0);
        }
    }
    void swim(P to,int study=0) {
        const float distance=length(to-p);
        metres+=distance;
        P direction=(to-p)*(1/distance);
        wait(int(ceilf(acosf(std::clamp(dot(direction,face),-1.f,1.f))*30/1.57f)));
        face=direction;
        float speed=0;
        for (int i=0;length(to-p)>.035f;++i) {
            assert(i<600);
            speed=(std::min)(1.12f,speed+.07f);
            P q=d.move(p,p+face*(speed/30));
            if (length(q-p)<.0001f) {
                printf("blocked %.2f %.2f %.2f to %.2f %.2f %.2f\n",p.x,p.y,p.z,to.x,to.y,to.z);
                fflush(stdout);
                assert(false);
            }
            p=q;
            wait(1);
        }
        wait(study*30);
    }
    void fill(int i) {
        swim(pockets[i],2);
        assert(d.near_at(p,true,511)==Breath && d.which==i);
        d.use(Breath,air,1800);
        assert(air==1800 && d.cooldown[i]==900 && d.near_at(p,true,511)==None);
        Dive copy=d;
        for (int j=0;j<899;++j) copy.step();
        assert(copy.near_at(p,true,511)==None);
        copy.step();
        assert(copy.near_at(p,true,511)==Breath);
    }
    void trip(bool bottle) {
        account::bottle=bottle;
        swim({-10,0,8.2f},1);
        swim({-10,0,2},2);
        swim({-10,-3,.2f},3);
        swim({-10,2,.2f},1);
        swim({-8,0,2},3);
        fill(0);
        swim({2,0,2},3);
        swim({6,0,1},2);
        swim({8,-2,2},3);
        swim({8,0,1},3);
        swim({10,1,-3},5);
        d.approach(p,{},{},false);
        assert(d.mirror==150);
        wait(150);
        d.approach(p,{},{},false);
        assert(!d.mirror);
        fill(1);
        swim({6,1,-3},4);
        swim({5,1,-3},2);
        assert(d.move(p,{2,1,-3}).x>4 && d.near_at(p,true,511)==Lift);
        d.use(Lift,air,1800);
        wait(41);
        assert(d.move(p,{2,1,-3}).x>4);
        wait(30);
        swim({1,1,-3},7);
        swim({-3,0,-3},9);
        fill(2);
        swim({-5,-2.3f,-3},3);
        swim({-6,-2.3f,-3},4);
        assert(d.move(p,{-9,-2.3f,-3}).x>-7);
        d.approach(p,p,{-1,0,0},false);
        d.approach(p,p,{1,0,0},true);
        assert(d.near_at(p,true,511)==Look);
        d.use(Open,air,1800);
        assert(!d.panel);
        d.approach(p,p,{-1,0,0},true);
        assert(d.near_at(p,true,511)==Open);
        d.use(Open,air,1800);
        wait(30);
        swim({-10,-2.3f,-3},4);
        swim({-11,-1,-3},6);
        assert(d.near_at(p,false,511)==None && d.near_at(p,true,511)==Take);
        d.use(Take,air,1800);
        wait(60);
        swim({-11.5f,6,-3});
        swim(local({X-11.5f*metre,-2560,Z-2*metre}));
        printf("bottle %d, %.1fm in %.2fs, minimum air %d, surfaced with %d\n",bottle,metres,ticks/30.,low,air);
    }
};
// Flood backwards from open sea with a swimmer-sized body in the entire
// building. Every free half-metre sample must connect to the surface.
void escapes(int stage) {
    Dive d;
    if (stage>0) d.lift=72;
    if (stage>1) d.panel=30;
    if (stage>2) d.skylight=30;
    constexpr int nx=65,ny=24,nz=29;
    const auto at=[=](int i) {return P{.5f*(i%nx)-16,.5f*(i/nx%ny)-4.75f,.5f*(i/(nx*ny))-6};};
    std::vector<int> cost(nx*ny*nz,-1);
    std::queue<int> queue;
    int free=0,seen=0,longest=0;
    for (int i=0;i<int(cost.size());++i) {
        const P p=at(i);
        bool solid=false;
        d.each([&](Block w) {
            if (p.x>w.a.x-.26f && p.x<w.b.x+.26f && p.y>w.a.y-.30f && p.y<w.b.y+.30f &&
                p.z>w.a.z-.27f && p.z<w.b.z+.27f) solid=true;
        });
        if (solid) continue;
        ++free;
        cost[i]=0;
        if (p.y>6.6f) { queue.push(i);cost[i]=1; }
    }
    while (!queue.empty()) {
        const int i=queue.front(); queue.pop();
        ++seen;
        longest=(std::max)(longest,cost[i]);
        for (int n:{1,-1,nx,-nx,nx*ny,-nx*ny}) {
            int j=i+n;
            if (j<0 || j>=int(cost.size()) || cost[j] || length(at(i)-at(j))>.51f) continue;
            if (length(d.move(at(j),at(i))-at(i))>.001f) continue;
            queue.push(j); cost[j]=cost[i]+1;
        }
    }
    // A closed room is not reachable until its door opens. On a reload
    // inside, approach() releases the door towards the way out.
    if (stage==3) for (int j=0;j<9;++j) {
        bool reachable=false;
        for (int i=0;i<int(cost.size());++i) if (cost[i]>0 && length(at(i)-tags[j])<.65f &&
            d.near_at(at(i),false,0)==Find && d.which==j) { reachable=true;break; }
        assert(reachable);
    }
    int closed=0;
    for (int i=0;i<int(cost.size());++i) if (cost[i]==0) {
        Dive copy=d;
        P p=at(i);
        copy.approach(p,{},{},false);
        if (copy.lift==d.lift && copy.panel==d.panel) {
            printf("no retreat %d %.1f %.2f %.1f\n",stage,p.x,p.y,p.z); fflush(stdout);
            assert(false);
        }
        ++closed;
    }
    assert(seen+closed==free && longest*.5f+6<55);
    printf("stage %d, %d positions to open water, %d behind closed doors, longest %.1fm to upper plane\n",
           stage,seen,closed,.5*(longest-1));
}
void record() {
    wchar_t folder[MAX_PATH];
    auto n=GetEnvironmentVariableW(L"LOCALAPPDATA",folder,MAX_PATH);
    assert(n>0 && n<MAX_PATH && wcsstr(folder,L"dive_test"));
    std::wstring file=std::wstring(folder)+L"\\dive.bin";
    Logbook a;
    assert(a.load(file));
    Dive d;
    for (int i=0;i<9;++i) {
        assert(d.near_at(tags[i],false,a.book.tags)==Find && d.which==i);
        a.book.tags|=1u<<i;
        assert(a.save() && d.near_at(tags[i],false,a.book.tags)==None);
    }
    assert(a.book.better(158,5900) && !a.book.better(158,5910) && a.book.better(158,5300));
    assert(a.save());
    Logbook b;
    assert(b.load(file) && b.book.tags==511 && b.book.ticks==5300);
    assert(kept::write(file,"bad",3));
    Logbook restored;
    assert(!restored.load(file) && restored.dirty && restored.book.tags==511);
    Book newer;
    ++newer.magic;
    assert(kept::write(file,&newer,sizeof newer));
    Logbook later;
    assert(!later.load(file) && later.locked && !later.save());
    std::set<std::string> flags;
    rig::Book marks;
    const auto note=[](const char*){};
    marks.step(flags,true,note);
    rig::call(rig::Lost);
    marks.step(flags,false,note);
    rig::happened(rig::Bag);
    marks.step(flags,false,note);
    rig::guest=0;
    flags.insert("rig_pier");
    assert((marks.step(flags,false,note)&rig::Lost) && !flags.count("rig_bag"));
    rig::happened(rig::Bag);
    marks.step(flags,false,note);
    assert(flags.count("rig_bag"));
}
}
int main() {
    for (bool bottle:{false,true}) Swimmer{}.trip(bottle);
    for (int i=0;i<4;++i) escapes(i);
    record();
}
