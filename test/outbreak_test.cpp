#include <cstdio>
#include "../src/city_orders.h"
#include "../src/city_reaction.h"
#include "../src/city_tool_pose.h"
using namespace trmod::outbreak;
static int count = 0;
#define CHECK(x) do { ++count; if (!(x)) { std::printf("FAIL %d %s\n",__LINE__,#x); return 1; } } while (0)
static Game make() {
    Game g;
    g.people.resize(9000);
    for (int i=1;i<9000;++i) { g.people[i].adult=true; g.streets.push_back(i); }
    return g;
}
int main() {
    {
        Case enemy; enemy.prey=-1;enemy.move=Spring;enemy.until=20;
        CHECK(!intercept(enemy,14) && intercept(enemy,15) && intercept(enemy,20) && !intercept(enemy,21));
        enemy.prey=9; CHECK(!intercept(enemy,18));
        enemy.prey=-1; enemy.move=Reel; CHECK(!intercept(enemy,18));
        Bag bag;
        CHECK(!bag.spend() && !bag.swap() && !bag.join());
        bag.take(Bat); CHECK(!bag.spend() && bag.wears==11);
        bag.take(Lid); CHECK(bag.swap() && bag.wears==11 && bag.spare==Lid);
        bag.wears=1; CHECK(bag.spend() && bag.type==Lid && bag.wears==8 && bag.spare==Hands);
        bag.take(Plank); CHECK(bag.join() && bag.type==Gong && !bag.spare);
        bag.take(Brick); CHECK(!bag.join() && bag.spare==Gong);
        bag.take(Plank); CHECK(bag.join() && bag.type==Maul);
        bag.take(Lid); bag.take(Brick); CHECK(bag.join() && bag.type==Buckler);
        for(int i=0;i<Tools;++i){
            CHECK(recipe(i,i)==Hands && recipe(i,Brick)==recipe(Brick,i));
            Swing v; CHECK(v.press(0,i,true,true) && v.limit()<=5 && v.limit()>0);
            CHECK(!v.covers(0,0) && !v.covers(0,-.2f) && v.covers(0,.67f) && !v.covers(0,1.58f));
        }
        Swing v;
        CHECK(v.press(10,Bat,true,false) && v.covers(.63f,1.18f) && !v.covers(.92f,.7f));
        CHECK(!v.impact(16) && v.impact(17)); v.resolve(17,3);
        CHECK(v.phase(17)==7 && v.phase(19)==7 && !v.impact(18));
        CHECK(!v.press(23,Bat,true,false) && v.buffered<0);
        CHECK(!v.press(24,Bat,true,false) && v.buffered==24);
        CHECK(v.press(29,Bat,false,false) && v.link==1 && v.impact(36));
        v.resolve(36,1); CHECK(v.press(56,Bat,true,false) && v.finisher() && v.heavy);
        CHECK(v.power()==4 && v.limit()==4); v.resolve(65,0);
        CHECK(v.press(79,Bat,true,false) && v.link==0); v.resolve(86,2);
        CHECK(v.press(107,Bat,true,false) && v.link==0);
        v.cancel(); CHECK(!v.moving(108) && !v.impact(108));
        CHECK(v.press(109,Maul,true,true) && v.impact(126)); v.resolve(126,2);
        CHECK(!v.press(144,Maul,true,true) && v.press(148,Maul,false,false) && v.heavy);
        RunSheet a; a.start(false); CHECK(a.door[0].status==Call::Waiting);
        a.start(true); CHECK(a.door[1].end==9000 && a.door[0].end==2250);
        CHECK(a.crates(-1)==Hands && a.crates(0)==Plank && a.crates(0)==Hands);
        CHECK(a.crates(3)==Lid && a.crates(4)==Hands);
        a.tally(0,3,1,false); CHECK(a.points==150);
        a.tally(90,2,2,true); CHECK(a.points==750 && a.best==5);
        a.tally(181,1,0,false); CHECK(a.streak==1 && a.best==5);
        auto& c=a.door[0]; c.wave=1;
        CHECK(!c.update(90,true,false) && !c.progress); c.wave=2;
        for(int i=100;i<189;++i)c.update(i,true,false);
        CHECK(!c.update(189,true,true) && !c.update(190,false,false) && c.progress==87);
        c.update(191,true,false); c.update(192,true,false);
        CHECK(c.update(193,true,false) && !c.update(194,true,false) && c.status==Call::Rescued);
        CHECK(a.door[1].update(9000,true,false) && a.door[1].status==Call::Missed);
        CHECK(a.finaleCount()==3 && a.grade()==0); a.cleared=2;
        CHECK(a.finaleCount()==1 && a.grade()==2); ++a.finalSaved; CHECK(a.grade()==3);
    }
    {
        using namespace trmod::reaction;
        auto aim=[](float x,float y,float yaw=0.f) {return trace({x,y,3},{0,0,-3},yaw,{}).zone;};
        CHECK(aim(0,1.60f)==Head && aim(0,1.33f)==Chest && aim(0,.99f)==Belly);
        CHECK(aim(-.27f,1.12f)==LeftArm && aim(.27f,1.12f)==RightArm);
        CHECK(aim(.12f,.37f)==RightLeg && aim(-.12f,.37f)==LeftLeg);
        CHECK(aim(.12f,.37f,3.14159f)==LeftLeg && aim(0,.27f)==Miss);
        CHECK(aim(.28f,1.6f)==Miss && aim(0,1.89f)==Miss);
        CHECK(trace({0,1.6f,3},{0,0,1},0,{}).zone==Miss);
        CHECK(trace({0,1.6f,3},{0,0,0},0,{}).zone==Miss);
        Shape s; s.height=1.47f;
        CHECK(trace({0,1.36f,3},{0,0,-1},0,s).zone==Head);
        Wound a,b;
        a.hit(RightLeg,10,0,1,true); a.hit(LeftArm,25,.5f,.5f,true);
        CHECK(a.legs(27)==1 && a.arms(27)==-1 && a.pace(27)<.36f);
        CHECK(b.pace(27)==1 && !b.active(27));
        CHECK(a.legs(566)==1 && !a.arms(566) && a.pace(750)>.9f);
        CHECK(!a.active(760) && a.pace(760)==1);
        b.hit(Belly,1,0,1,false);
        CHECK(b.force(4)==1 && b.pace(4)<.12f && b.pace(84)<1 && b.pace(155)==1);
        Case c; c.move=Spring; c.until=24;
        CHECK(c.committed(24) && c.committed(35) && !c.committed(37));
        c.move=Reel; CHECK(!c.committed(13));
    }
    {
        using namespace trmod::street;
        Rig rig{}; Frame pose{}; pose.n=rig.n=15;
        rig.bones[8]={7,80,0,0}; rig.bones[9]={8,0,128,0}; rig.bones[10]={9,0,109,0};
        CHECK(!tool_stroke(rig,pose,2,0));
        Rig lowerBody=rig; lowerBody.bones[8].parent=0;
        CHECK(!tool_stroke(lowerBody,pose,2,7));
        rig.bones[14].parent=7;
        CHECK(tool_stroke(rig,pose,2,7));
        CHECK((decode(pose.rot[7])*decode(pose.rot[14])).z.z>.998f);
        const auto upper=decode(pose.rot[7])*decode(pose.rot[8]),forearm=upper*decode(pose.rot[9]);
        const auto palm=forearm*decode(pose.rot[10]);
        CHECK(palm.z.z>.97f && (upper.y*128.f+forearm.y*109.f).z>215.f);
        CHECK(tool_stroke(rig,pose,1,7));
        CHECK((decode(pose.rot[7])*decode(pose.rot[8])*decode(pose.rot[9])*decode(pose.rot[10])).x.z>.97f);
        CHECK(!tool_stroke(rig,pose,2,14));
        for(int i=Bat;i<Tools;++i)for(int style=0;style<3;++style){
            auto strike=pose;
            CHECK(tool_stroke(rig,strike,i,7,style));
            const auto elbow=decode(strike.rot[7])*decode(strike.rot[8]), wrist=elbow*decode(strike.rot[9]);
            CHECK((elbow.y*128.f+wrist.y*109.f).z>210.f);
        }
    }
    Game g=make();
    for(int i=0;i<1000;++i) g.advance();
    CHECK(!g.active() && !g.ticks && !g.start(0) && !g.start(-1) && !g.start(9000));
    CHECK(g.start(41) && g.hostile(41) && !g.start(43));
    CHECK(g.seize(41) && !g.seize(41));
    for(int i=0;i<4;++i) CHECK(!g.tap());
    CHECK(g.tap() && g.grip<0 && !g.deadline && !g.seize(41));
    for(int i=0;i<90;++i) g.advance();
    CHECK(g.seize(41));
    for(int i=0;i<72;++i) g.advance();
    CHECK(g.deadline==g.ticks+fatal && g.grip<0);
    const int original=g.deadline;
    for(int i=0;i<120;++i) g.advance();
    CHECK(g.seize(41));
    for(int i=0;i<72;++i) g.advance();
    CHECK(g.deadline==original);
    while(g.ticks<original-1) g.advance();
    CHECK(g.alive); g.advance(); CHECK(!g.alive);
    g=make();
    CHECK(g.start(1)); g.advance();
    CHECK(g.bite(2) && !g.bite(2) && !g.bite(0));
    for(int i=0;i<incubation-1;++i) g.advance();
    CHECK(!g.hostile(2) && g.ill==1);
    g.advance(); CHECK(g.hostile(2) && g.ill==0 && g.roaming==2);
    CHECK(g.bite(3) && !g.save(3));
    CHECK(g.strike(2,1,true) && g.down==1);
    CHECK(!g.strike(1,2) && g.strike(1,2,false,true));
    CHECK(g.people[1].fall!=g.people[2].fall);
    CHECK(!g.strike(3,3,true) && !g.strike(0,10,true));
    CHECK(attack(3,1)==Spring && attack(.8f,1)==Claw && attack(.8f,2)==Grab);
    bool head=false;
    CHECK(shot(0,-1.61f,12,0,0,1,head)>0 && head);
    CHECK(shot(0,-1.13f,12,0,0,1,head)>0 && !head);
    CHECK(shot(.45f,-1.62f,12,0,0,1,head)<0);
    g=make(); CHECK(g.start(8) && g.seize(8));
    for(int i=0;i<30*60*30;++i) { g.advance(); g.district([](int id){return id==12;}); if(i==72) { CHECK(g.deadline); g.release(); g.deadline=0; } }
    CHECK(g.roaming>8900 && !g.hostile(12) && !g.hostile(0));
    std::printf("30 minutes: %d of 8999, one in sight protected\n",g.roaming);
    CHECK(g.seize(8));
    for(int i=0;i<72;++i) g.advance();
    g.broadcast(); CHECK(g.stage==Alert && g.deadline);
    g.dose(); CHECK(g.stage==Serum && !g.deadline && g.save(8) && !g.bite(8));
    g.broadcast(); for(int i=0;i<449;++i) g.advance();
    CHECK(g.active()); g.advance();
    CHECK(g.stage==Clear && !g.active() && g.people.empty() && !g.ill && !g.roaming);
    std::printf("RESULT ALL PASS (%d)\n",count);
    return 0;
}
