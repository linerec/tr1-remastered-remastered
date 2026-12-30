// Link only city_beach.cpp. Exercise the actual year pass, replacing the city,
// the card and clock. Optional terrain is the sand worker's sampled 1/4 x 1/8 mesh.
#include "beach_stage.inl"
namespace trmod::yearshow {
int count(Stage& s,float hour,int date,float rain=0,float wind=.25f) {
    s.folk.clear();s.things=0;s.hour=hour;s.day=date;s.rain=rain;s.wind=wind;s.t=hour*180;
    trmod::tide::current=trmod::tide::level(s.day,s.hour);
    strand::show(s);
    int seats=0, steps=0, children=0;
    for(auto& q:s.folk) {
        auto& w=q.now;
        if (w.motion[3]==-7.5f) { ++seats; assert(w.motion[1]==164); }
        if (w.act==city::ActWalk) ++steps;
        if (w.act==city::ActLaugh) assert(w.felt!=0);
        // (whoever pushes a shrimp net at low water walks knee deep: that is where the shrimps are)
        const float deep=w.beach==city::BeachPaddle || w.beach==city::BeachSplash ? 105.f : q.owner>>32==2 ? 200.f : 0.f;
        if (w.beach!=city::BeachBreast && w.beach!=city::BeachCrawl && w.beach!=city::BeachTread && w.p[1]<trmod::tide::water(350,44)-deep) {
            fprintf(stderr,"too deep: act %d beach %d at u %.2f v %.2f height %.0f, water %.0f\n",int(w.act),int(w.beach),w.p[0]/1024,w.p[2]/1024,w.p[1],trmod::tide::water(350,44));
            assert(!"too deep");
        }
    }
    int n=strand::report.n;
    for(int i=0;i<n;++i) children+=strand::report.folk[i].small;
    printf("day %d %5.2f rain %.2f wind %.2f people %d seats %d walking %d children %d items %d\n",date,hour,rain,wind,n,seats,steps,children,s.things);
    return n;
}
}
#include "beach_room.inl"
int main(int argc,char** argv) {
    using namespace trmod;
    using namespace trmod::yearshow;
    if (argc>1) {
        FILE* f=nullptr;
        if(fopen_s(&f,argv[1],"rb") || !f) return 2;
        auto n=fread(city::bed,1,sizeof city::bed,f);
        fclose(f);assert(n==sizeof city::bed);
        city::sample=true;
    }
    strand::open();
    Stage s;
    s.folk.reserve(256);
    if(argc>2 && !strcmp(argv[2],"room")) return audit(s,argc>3 ? 1 : 30);
    int august=count(s,13,220);
    fflush(stdout);
    assert(august>=200 && august<=220);
    auto before=s.folk;
    int may=count(s,13,130);
    assert(may>=45 && may<=60);
    assert(count(s,13,16)<=8);
    assert(count(s,8.7f,16)>=4);
    assert(count(s,7.2f,170)>=5);
    assert(count(s,13,221,.8f)<=5);
    assert(count(s,13,222,0,.92f)<=5);
    assert(count(s,22,220)==6);
    assert(count(s,23.95f,220)==0);
    assert(count(s,13,220)==august);
    for(size_t i=0;i<s.folk.size();i++) {
        auto& a=s.folk[i].now;auto& b=before[i].now;
        assert(a.act==b.act && a.yaw==b.yaw && !memcmp(a.p,b.p,sizeof a.p));
    }
    for(float t=9;t<19;t+=.5f) count(s,t,220);
    // Sample actual positions after yielding to the crowd and to the tide,
    // in addition to the analytical route test in city_beach_test.cpp.
    int furthest=0,observed=0,crossed=0;
    for(int date:{130,180,195,212,213,216,217,220,226,228,235,238,242}) for(int step=0;step<=200;step++) {
        s.day=date;
        s.hour=9+step*.046f;
        s.t=s.hour*180;
        s.folk.clear();
        trmod::tide::current=trmod::tide::level(s.day,s.hour);
        strand::show(s);
        const auto& r=strand::report;
        int distant=0;
        assert(r.n<=220 && s.folk.size()==size_t(r.n));
        for(int j=0;j<r.n;j++) {
            const auto& a=r.folk[j];
            const auto& w=s.folk[j].now;
            ++observed;
            assert(a.purpose && a.purpose[0]);
            if (std::hypot(a.x-s.ex,a.z-s.ez)>60*434) ++distant;
            if(w.act==city::ActWalk || w.act==city::ActRun)
                if (beach::clearance({a.x/1024,a.z/1024})<=.19f) {
                    fprintf(stderr,"in a groyne: day %d %.2f h tide %.2f, owner %llx at u %.2f v %.2f (%.2f), %s\n",date,s.hour,trmod::tide::now(),
                            (unsigned long long)s.folk[j].owner,a.x/1024,a.z/1024,beach::clearance({a.x/1024,a.z/1024}),a.purpose); ++crossed;
                }
            if(w.beach!=city::BeachBreast && w.beach!=city::BeachCrawl)
                assert(a.y>=trmod::tide::water(350,44)-(w.beach==city::BeachPaddle || w.beach==city::BeachSplash ? 105.f : s.folk[j].owner>>32==2 ? 200.f : 0.f));
            for(int k=0;k<j;k++) {
                const auto& b=r.folk[k];
                if(std::abs(a.y-b.y)<260 && std::abs(a.x-b.x)<239)
                    if (std::hypot(a.x-b.x,a.z-b.z)<.55f*434) {
                        fprintf(stderr,"two in one place: day %d %.2f h, owners %llx %llx at u %.2f v %.2f, %.2f m: %s / %s\n",date,s.hour,(unsigned long long)s.folk[j].owner,
                                (unsigned long long)s.folk[k].owner,a.x/1024,a.z/1024,std::hypot(a.x-b.x,a.z-b.z)/434,a.purpose,b.purpose); ++crossed;
                    }
            }
        }
        furthest=std::max(furthest,distant);
    }
    printf("%d positions, up to %d beyond 60 m\n",observed,furthest);
    assert(!crossed);
    assert(furthest>=16);
    // A running shower should empty the sands, with no unclaimed chairs.
    int fair=count(s,14,220);
    int running=count(s,14.01f,220,.42f);
    assert(running>50 && running<=fair);
    assert(count(s,14.53f,220,.42f)==3);
    s.rain=0;
    assert(count(s,12,220)>=150);
    const auto& a=strand::report.folk[0];
    assert(beach::purpose(a.x,a.y,a.z,20));
    beach::Neighbours group;
    beach::nearby(a.x,a.y,a.z,400,group);
    assert(group.n>0);
    // Put Lara next to a digging child, then in front of the football.
    beach::Crossing crossing[64];
    for (const auto& f:s.folk) if(f.now.beach==city::BeachDig) {
        const auto& p=f.now.p;
        beach::step({p[0]+301,p[1],p[2],0},crossing);
        break;
    }
    count(s,12,220);
    bool shown=false;
    for(const auto& f:s.folk)
        if(std::abs(f.now.motion[0]+48*1.7f/1.72f)<.01f && (f.now.flags&city::PersonLooks))
            shown=true;
    assert(shown);
    auto ball=strand::flying;
    beach::step({ball.x,ball.y-48,ball.z,0},crossing);
    count(s,12,220);
    assert(strand::kicked==strand::second);
    beach::step({-1e6f,0,0,0},crossing);
    auto now=std::chrono::steady_clock::now();
    for(int k=0;k<2000;++k) {
        s.folk.clear();s.things=0;s.hour=12+k/10800.f;s.t=s.hour*180;
        trmod::tide::current=trmod::tide::level(s.day,s.hour);
    strand::show(s);
    }
    printf("headless stage %.3f ms\n",std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-now).count()/2000);
    return 0;
}
