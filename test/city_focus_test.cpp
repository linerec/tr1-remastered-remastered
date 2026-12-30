// Link with city_focus.cpp and city_odd.cpp only. Run with assertions on.
#include "city_focus.h"
#include "city_world.h"
#include "city_people.h"
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <random>
using namespace trmod;
using namespace focus;
namespace {
bool wall(const float a[3],const float b[3]) { return (a[0]>18*434)!=(b[0]>18*434); }
bool ground(int,Point q) { return q.z>=-4 && q.x<18; }
int telephone(int,Point& p) {p={12,16};return 9;}
float gap(Point p,Point q) {return std::hypot(p.x-q.x,p.z-q.z);}
void measures() {
    odd::Sample b; odd::Watch w;
    auto has=[&](odd::Kind k,int times=1) {
        auto out=w.read(b);
        for(int j=0;j<out.n;++j) if(out.item[j].kind==k) {
            assert(out.item[j].count==times);
            if(k==odd::Jump) assert(out.item[j].look==(times<3));
            return true;
        }
        return false;
    };
    b.speed=4;w.read(b);
    for(int i=1;i<=3;++i) {
        b.time+=.4;b.state=3;b.ground=false;assert(has(odd::Jump,i));
        b.time+=.2;b.state=2;b.ground=true;w.read(b);
    }
    b.time+=.25;b.water=1;assert(has(odd::In));b.time+=.4;assert(!has(odd::In));
    b.time+=.5;b.water=0;assert(has(odd::Out));
    b.speed=0;b.range=2;b.near_id=3;b.facing=1;
    for(int i=0;i<=6;++i) {b.time++;assert(has(odd::Stare)==(i==6));}
    b.citizen=true;b.cries=true;
    b.time++;assert(!has(odd::Cry));b.time++;assert(has(odd::Cry));b.time++;assert(!has(odd::Cry));
}
void openings() {
    Stage stage; Frame f;Person p;
    f.day=23;f.people=&p;f.count=1;f.ground=ground;
    p.p={0,2};p.courage=78;p.slot=0;
    const world::Line* heard[3]={};
    for(int k=0;k<3;++k) {
        p.id=uint32_t(k+1);f.now=100*k;
        Crowd* c=stage.open({"hard_fall",{}},f);assert(c);
        stage.step(f);f.now+=2;stage.step(f);
        auto l=c->voice.line;assert(l && c->voice.to==-2);
        for(int j=0;j<k;++j) assert(std::wcscmp(heard[j]->en,l->en) && std::wcscmp(heard[j]->ko,l->ko));
        heard[k]=l;
        std::printf("Helper %d day %d: %ls\n",k+1,f.day,l->en);
        for(int i=0;i<200 && stage.active();++i) {f.now+=.2;stage.step(f);}
        assert(!stage.active());
    }
}
void rail() {
    Stage stage; Person p[6];Frame f;
    f.count=6;f.people=p;f.submerged=true;
    for(int i=0;i<6;++i) {p[i].id=uint32_t(i);p[i].slot=i;p[i].p={float(i),3};p[i].dz=-1;}
    p[0].with=1;p[1].with=0;p[1].age=7;p[1].p={0,1};
    assert(stage.open({"into_the_water",{}},f));stage.step(f);
    minds::Move adult,kid;
    assert(stage.move(0,adult) && adult.act==city::ActTurnsChild && adult.at==(minds::kSlotAt|1));
    assert(stage.move(1,kid) && kid.act==city::ActTurned && kid.at==minds::kSlotAt);
    f.now=.6;stage.step(f);
    assert(stage.move(0,adult) && adult.act==city::ActWalk && adult.off>4 && adult.as==city::ActWithChild);
    assert(stage.move(1,kid) && kid.as==city::ActChildAlong && !kid.up);
    int leaves=0;double last=-1;
    for(int i=4;i<60;++i) {
        f.now=i*.2;stage.step(f);
        int left=0;
        for(auto& c:stage.groups) if(c.type) for(int j=0;j<c.n;++j) if(c.m[j].gone) ++left;
        if(left>leaves) {assert(left==leaves+1 && f.now-last>=2);last=f.now;leaves=left;}
    }
    assert(leaves>=2);
    std::printf("Rail: child turned first, %d separate departures during the pause\n",leaves);
}
void traffic_cases() {
    for(unsigned facts : {odd::CrashHit,odd::NearMissed,odd::WildDriving,odd::OnPavement}) {
        Stage stage; Person p[6];Frame f;
        f.count=6;f.people=p;f.riding=true;f.killing=true;
        for(int i=0;i<6;++i) {
            p[i].slot=i;p[i].id=uint32_t(i);p[i].p={float(i),1};p[i].dz=-1;
        }
        p[0].trained=true;p[0].courage=80;p[3].age=8;p[3].with=2;p[2].with=3;p[2].woman=true;
        Event e={"crash",{},0,facts==odd::CrashHit || facts==odd::NearMissed?1u:none,none,facts};
        if(facts==odd::CrashHit) {
            f.killing=false;assert(!stage.open(e,f));f.killing=true;
            e.subject=3;assert(!stage.open(e,f));e.subject=1;
        }
        auto c=stage.open(e,f);assert(c);
        int said=0;
        for(int i=0;i<65 && c->type;++i) {
            f.now=i*.2;stage.step(f);
            if(facts==odd::WildDriving) {
                assert(c->n<=2);
                for(int j=0;j<c->n;++j) {minds::Move m;if(stage.move(c->m[j].human.id,m)) assert(m.act!=city::ActWalk);}
            }
            if(c->voice.line && !c->voice.shown) {
                auto line=c->voice.line;
                std::printf("Traffic %u: %s | %ls\n",facts,line->key,line->en);
                if(!said && (facts==odd::CrashHit || facts==odd::NearMissed)) assert(std::strstr(line->key,"crash helper"));
                if(facts==odd::NearMissed && said==1) assert(std::strstr(line->key,"react.relieved"));
                ++said;c->voice.shown=true;
            }
        }
        assert(said>0);
        if(facts==odd::WildDriving) assert(!c->type && said<=2);
    }
}
}
// A quay eight metres above the water: who stands back from the edge sees her leap, never the water below it.
bool quay_wall(const float a[3],const float b[3]) {
    for(int i=1;i<400;++i) {float t=i/400.f;if(a[2]+t*(b[2]-a[2])>0 && a[1]+t*(b[1]-a[1])<-20) return true;}
    return false;
}
bool on_quay(int,Point q) {return q.z>=.3f;}
void quay() {
    int crowd[2]={},edge[2]={};
    for(int leapt=0;leapt<2;++leapt) {
        Stage stage;Person p[10];Frame f;minds::World w;w.wall=quay_wall;
        f.world=&w;f.people=p;f.count=10;f.ground=on_quay;f.submerged=true;f.her={0,-3};f.y=-8;f.eye={0,-9};
        for(int i=0;i<10;++i) {p[i].id=uint32_t(i+1);p[i].slot=i;p[i].p={-7.f+1.6f*i,3.5f+(i%4)*2.2f};p[i].dz=-1;p[i].courage=30+6*i;}
        Event e{"into_the_water",{0,-3}};e.y=-8;
        if(leapt) {e.leapt=true;e.rim={0,.4f};}
        assert(stage.open(e,f));
        for(int k=0;k<60;++k) {
            f.now+=.2;stage.step(f);
            for(int i=0;i<10;++i) {
                minds::Move m;
                for(auto& c:stage.groups) if(c.type) for(int j=0;j<c.n;++j) if(c.m[j].human.id==p[i].id && c.m[j].set) {
                    Point g=c.m[j].goal;float d=gap(g,p[i].p);
                    if(d>.05f) {float s=(std::min)(1.f,.3f/d);p[i].p.x+=s*(g.x-p[i].p.x);p[i].p.z+=s*(g.z-p[i].p.z);}
                }
            }
        }
        for(auto& c:stage.groups) if(c.type) crowd[leapt]+=c.n;
        for(auto& q:p) if(gap(q.p,{0,.4f})<5) ++edge[leapt];
    }
    std::printf("Quay: %d of ten took part before, %d now; %d and %d within five metres of the edge\n",crowd[0],crowd[1],edge[0],edge[1]);
    assert(crowd[1]>=5 && edge[1]>=4);
}
int main() {
    measures();openings();rail();quay();traffic_cases();
    std::mt19937 rng(1997);
    int words=0, checked=0, aided=0, escapes=0;
    double total=0,worst=0;
    minds::World world_; world_.wall=wall;
    for(int trial=0;trial<1000;++trial) {
        Stage s; Frame f; Person p[36];
        f.people=p; f.count=6+int(rng()%31);f.ground=ground;f.phone=telephone;f.world=&world_;
        f.gun=trial%4<2;f.killing=true;f.day=11;f.her={-9,0};f.eye={0,-8};
        for(int i=0;i<f.count;++i) {
            auto& a=p[i];a.slot=i;a.id=uint32_t(i);
            a.p={float(int(rng()%27)-5),float(int(rng()%18)-3)};
            a.age=6+int(rng()%70);a.trained=rng()%10==0;
            a.courage=int(rng()%99);a.warmth=int(rng()%99);a.worry=int(rng()%99);a.dx=-1;a.dz=0;
        }
        p[0].p={10,0};p[0].age=31;p[0].courage=74;p[0].trained=(trial%2==0);
        p[1].age=9;p[1].with=2;p[1].p={5,2};p[2].age=32;p[2].with=1;p[2].p={6,2};
        p[3].p={-4,0};p[3].age=25;
        bool casualty=trial%5!=4;
        auto key=casualty?"man_down":f.gun?"gun_out":trial%2?"into_the_water":"up_a_front";
        f.submerged=!casualty && !f.gun && trial%2; f.high=!casualty && !f.gun && !f.submerged;
        if(casualty) {
            assert(!s.open({key,{},9,1},f));f.killing=false;assert(!s.open({key,{},9,92},f));
            f.killing=true;if(f.gun) s.fired(0);
        }
        Crowd* c=s.open({key,{},9,casualty?92u:none},f);assert(c);
        if(casualty) assert(!s.open({"famous_face",{},0,0},f));
        for(int tick=0;tick<100;++tick) {
            f.now=tick*.2;
            auto then=std::chrono::steady_clock::now();
            s.step(f);
            auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-then).count();
            total+=ms;worst=(std::max)(ms,worst);
            if(tick==0 && casualty) {assert(c->find(Helper)>=0);++aided;}
            if(tick==1) {
                // Dripping and swimming are part of the harbour incident. Use independent events.
                if(f.submerged) assert(s.open({"dripping",{6,4}},f)==c);
                assert(s.open({"in_tears",{6,4}},f));assert(s.open({"quarrel",{14,1}},f));
                assert(!s.open({"performs",{0,7}},f));
            }
            bool taken[36]={};
            int active=0;
            for(auto& crowd:s.groups) if(crowd.type) {
                ++active;assert(crowd.n<=14);
                if(crowd.voice.line) {
                    assert(crowd.voice.cause && *crowd.voice.cause && crowd.voice.until>f.now);
                    assert(f.now-crowd.began>=2 && crowd.voice.speaker>=0 && crowd.voice.speaker<crowd.n);
                    if(!crowd.voice.shown) {++words;crowd.voice.shown=true;}
                }
                for(int j=0;j<crowd.lines;++j) for(int k=0;k<j;++k) assert(std::wcscmp(crowd.used[j]->en,crowd.used[k]->en));
                for(int j=0;j<crowd.n;++j) {
                    auto& a=crowd.m[j];if(a.gone) continue;
                    int slot=a.human.slot; assert(!taken[slot]); taken[slot]=true;
                    minds::Move m;assert(s.move(a.human.id,m));++checked;
                    if(crowd.danger && a.human.age<18) {
                        assert(a.role==Child || a.role==Fleer);
                        if(m.act==city::ActWalk) assert(m.at&minds::kOffAt);
                    }
                    if(f.gun && m.act==city::ActWalk) {
                        assert(!(m.at==minds::kLaraAt));
                        if(m.at&minds::kOffAt) {assert(m.off>0);++escapes;}
                        else {
                            Point q=a.goal;
                            if(!minds::at_place(m.at)) {float x,z;assert(s.point(m.at,x,z));q={x/434,z/434};assert(ground(slot,q));}
                            for(int k=0;k<=10;++k) {
                                float l=k/10.f;Point start=a.human.p;
                                assert(gap({start.x+(q.x-start.x)*l,start.z+(q.z-start.z)*l},f.her)>5.99f);
                            }
                            assert(a.human.age>=18);
                            if(crowd.down && f.now<6 && a.role==Helper) assert(a.human.trained || a.human.courage>=85);
                        }
                    }
                }
            }
            assert(active<=3);
        }
    }
    std::printf("1000 focuses, %d casualties with a helper, %d movement checks, %d escapes, %d utterances\n",aided,checked,escapes,words);
    std::printf("Stage.step mean %.6f ms at 5 Hz, amortised %.6f ms/control, max %.6f ms\n",total/100000,total/600000,worst);
}
