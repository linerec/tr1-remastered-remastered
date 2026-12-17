#include "../src/encounter.h"
#include <cstdio>
#include <cstring>
using namespace trmod;
using namespace encounter;
int main(){
    int failed=0;
    auto check=[&](bool ok,const char* why){
        if(!ok){std::printf("FAIL %s\n",why);++failed;}
    };
    const Profile porter{75,65,39},shy{29,12,88};
    const street::Pose person{0,0,0,street::pi};
    auto approach=[&](float d,float speed,bool seen=true){
        return measure({0,0,-d,0},{0,0,-d-speed,0},person,seen,false,false);
    };
    Memory m;
    check(m.sense(approach(810,0,false),porter,25)==None,"occlusion");
    auto high=measure({0,560,-300,0},{0,560,-330,0},person,true,false,false);
    check(m.sense(high,porter,25)==None,"different floors");
    check(m.sense(approach(915,950),porter,25)==Notice,"teleport is not a collision");
    m.start(Notice);
    check(m.sense(approach(641,44),porter,25)==Yield,"run-up");
    m.start(Yield);
    check(m.sense(approach(335,33),porter,25)==Jostle,"failed dodge");
    check(m.sense(approach(326,31),porter,25)==None,"single shoulder check");
    for(int n=0;n<70;++n){m.tick();m.sense(approach(2200,0),porter,25);}
    m.interrupt();
    check(m.sense(approach(1180,0),porter,25)==Remember,"recognise returning visitor");
    m.start(Remember);
    check(m.sense(approach(593,36),porter,25)==Yield,"remembering does not block avoidance");
    m.start(Yield);m.interrupt();
    check(m.sense(approach(573,36),porter,25)==None,"do not sidestep twice");
    check(m.sense(approach(328,33),porter,25)==Warn,"warn repeat offender");
    for(int n=0;n<850;++n)m.tick();
    check(!m.friction,"memory decays");
    Memory bystander;
    check(!bystander.overhear(porter,13,4300,100,200),"distant commotion ignored");
    check(bystander.overhear(shy,13,3100,100,200) && bystander.delay &&
          bystander.sourceZ==200 && bystander.act==None,"look without stopping patrol");
    for(int n=0;n<60;++n)bystander.tick();
    check(!bystander.interest && !bystander.overhear(shy,13,1200,200,200),"single glance then return");
    Memory personal;
    int protests=0;
    for(int n=0;n<240;++n){
        auto a=personal.sense(approach(392,0),porter,25);
        if(a==Uneasy)++protests;
    }
    check(protests==1,"standing close is a single incident");
    auto guard=approach(835,0);guard.threatening=true;
    Memory edge;
    check(edge.sense(guard,shy,4)==Duck && edge.sense(guard,shy,4)==None,"threat cooldown");
    edge={};
    check(edge.sense(guard,porter,25)==Guard,"brave person braces");
    check(edge.hit(porter,1,false,true)==spar::Watch,"benefit of doubt");
    check(edge.hit(porter,2,false,true)==spar::Angry,"second contact");
    check(edge.hit(porter,3,false,false)==spar::Rush,"deliberate escalation");
    check(edge.hit(porter,3,true,false)==spar::Flee,"butler keeps the tray");
    check(edge.hit(shy,2,false,false)==spar::Flee,"fear");
    Memory sorry;
    check(sorry.apologise(porter,0)==None,"nothing to apologise for");
    sorry.offend(1);
    check(sorry.apologise(porter,1)==Accepted && !sorry.friction,"accept a first apology");
    sorry.offend(2);
    check(sorry.apologise(porter,1)==None,"cannot spam apologies");
    for(int n=0;n<300;++n)sorry.tick();
    check(sorry.apologise(porter,1)==Rejected && sorry.friction==2,"temper and lingering mistrust");
    Memory hurt;
    hurt.offend(2);
    check(hurt.apologise(shy,2)==Rejected && hurt.friction==2,"repeated blows cannot be erased");
    Swing s{spar::Right,0,9};
    check(s.score({0,-278},0)<0 && s.score({0,249},230)<0,"no hits behind or upstairs");
    check(s.score({260,299},0)<0 && s.score({0,427},0)<0,"empty swing");
    check(s.score({56,248},0)>=0 && s.score({56,248},0)<s.score({98,341},0),"near pedestrian intercepts");
    street::Frame gait{},punch{};
    gait.n=punch.n=15;gait.root[1]=-450;punch.root[1]=-401;
    gait.rot[2]=0x48000;punch.rot[8]=0x23800;
    int contacts=0;
    for(int i=0;i<25;++i){
        s.advance();
        if(!s.contact())continue;
        ++contacts;
        auto out=gait;s.overlay(out,punch);
        check(!std::memcmp(&out,&gait,20+4*7) && out.rot[8]==punch.rot[8],"upper body only");
    }
    check(contacts==1 && !s.active(),"one contact per press");
    if(!failed)std::puts("ALL PASS");
    return failed?1:0;
}
