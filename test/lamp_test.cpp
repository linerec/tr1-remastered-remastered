#define NOMINMAX
#include "../src/lamp_core.h"
#include "../src/lamp_arm.h"
#include "../src/lamp_kept.h"
#include <cstdio>
#include <fstream>
#include "../src/quest.h"
namespace trmod {uint8_t* g_base=nullptr;void log(const char*,...){} bool cfg_testing(){return true;}}
using namespace trmod;
using namespace lamp;
#define CHECK(x) do{if(!(x)){printf("failed at %d: %s\n",__LINE__,#x);return 1;}}while(0)
int main(){
    quest::Script script;
    for(bool ko:{false,true}){
        const char* path=ko?"laras_home/quests/lamp.ko.quest":"laras_home/quests/lamp.quest";
        std::ifstream file(path,std::ios::binary);
        CHECK(file);
        std::string source((std::istreambuf_iterator<char>(file)),{});
        quest::parse(source,path,script,ko);
        quest::check(script);
        for(auto& p:script.problems)puts(p.c_str());
        CHECK(script.problems.empty() && script.talks.size()==1);
        auto& q=script.talks.front();
        CHECK(q.lines.size()==3 && q.lines[2].words=="Well, I do have a ticket.");
        CHECK((q.lines[0].text[0]>127)==ko && q.actions.size()==1 && q.actions[0].arg=="lamp_take");
    }
    for(int i=0;i<100;++i){
        posture::Joint arm[3]{};
        arm[1].p={0,125,0};arm[2].p={0,235,0};
        CHECK(solve(arm,{},(i%50+1)/50.f,i<50?street::V{}:street::V{-.15f,-.21f,.72f}));
        auto u=arm[1].p-arm[0].p,v=arm[2].p-arm[1].p;
        CHECK(fabsf(norm(u)-125)<.01f && fabsf(norm(v)-110)<.01f);
        CHECK(dot(unit(v),arm[2].r.y)>.10f);
    }
    Swing s;
    float peak=0;
    for(int i=0;i<18000;++i){
        s.step(i%127?28.f*std::sin(.2f*i):10000.f);
        CHECK(std::isfinite(s.angle) && std::abs(s.angle)<=.72f);
        peak=std::max(peak,std::abs(s.angle));
    }
    CHECK(peak>.2f);
    for(int i=0;i<180;++i)s.step(0);
    CHECK(std::abs(s.angle)<.001f);
    Wick w;
    for(int i=0;i<1200;++i){w.step(true); CHECK(w.high && w.range(false)==2604 && w.range(true)==2170);}
    CHECK(w.strength()<.6f);
    for(int i=0;i<90;++i){w.step(true);CHECK(!w.high && w.range(false)==868);}
    for(int i=0;i<1800;++i){CHECK(w.oil<3600);w.step(false);}
    CHECK(w.oil==3600 && w.used==1200);
    for(int round=0;round<4;++round){
        for(int i=0;i<1200;++i)w.step(true);
        for(int i=0;i<1800;++i)w.step(false);
    }
    CHECK(w.used==6000 && !w.high && w.oil==3600);
    Startle a,b;
    for(int i=0;i<=1080;++i){
        CHECK(a.stop(i,true)==(i%360<36));
        CHECK(b.stop(i,i==8 || i==80)==(i>=8 && i<44));
    }
    int prints=0;
    for(int i=0;i<30;++i)if(float d=print_at(i,99999)){
        ++prints;CHECK(d+.14f*metre<=6*metre);
    }
    CHECK(prints>=5 && !print_at(0,10));
    using namespace lamp_kept;
    auto name=L"lamp_test_"+std::to_wstring(GetCurrentProcessId())+L".bin";
    for(auto end:{L"",L".old",L".broken",L".tmp"})CHECK(GetFileAttributesW((name+end).c_str())==INVALID_FILE_ATTRIBUTES);
    auto& store=detail::store();store.open(name);
    CHECK(!has(Left) && !has());give(Left);CHECK(has(Left) && !has());give();
    CHECK(!store.dirty && kept::write(name,"cut",3,nullptr,0,false));
    detail::Store back;back.open(name);CHECK(back.dirty && back.bits==(Left|Taken));
    back.save();CHECK(!back.dirty);
    detail::Store again;again.open(name);CHECK(again.bits==(Left|Taken));
    for(auto end:{L"",L".old",L".broken"})DeleteFileW((name+end).c_str());
    printf("ALL PASS lamp: English/Korean, 100 IK poses, swing %.3f rad, 1200/1800 ticks, 36/360 ticks, %d prints, truncated file recovered OK\n",peak,prints);
}
