#include "../src/market_props.h"
#include <cstdio>
using namespace trmod;
using namespace propfx;
static int errors=0;
#define CHECK(x) do{if(!(x)){std::printf("FAIL line %d %s\n",__LINE__,#x);++errors;}}while(0)
int main(){
    Cable rope;
    auto table=[](V& p){if(p.y>70)p.y=70;};
    V a{},b{350,-120,0};
    for(int i=0;i<120;++i)rope.tick(a,b,485,{0,0,1},table);
    CHECK(norm(rope.x[0]-a)==0 && norm(rope.x[18]-b)==0);
    for(int i=0;i<18;++i){
        CHECK(rope.x[i].y<=70 && norm(rope.x[i+1]-rope.x[i])<34);
    }
    V mid=rope.x[9];
    b.z=40;rope.tick(a,b,485,{0,0,1},table);
    CHECK(norm(rope.x[18]-b)==0 && norm(rope.x[9]-mid)<20);
    for(int i=0;i<30;++i)rope.tick(a,b,485,{0,0,1},table);
    CHECK(norm(rope.x[9]-mid)>1);
    b={1500,5,0};
    rope.tick(a,b,485,{0,0,1},table);
    CHECK(norm(rope.x[9]-b*.5f)<10);
    World<3,1> small;
    for(int i=0;i<3;++i)CHECK(small.add({{},market::fruit,0,0})==i);
    CHECK(small.add({})==-1);
    CHECK(small.release(0,{10,0,0}) && !small.release(1,{}));
    small.reset();CHECK(small.release(1,{}) && small.active==1);
    // Check the actual desk pose, both sockets and the table projection.
    props::modelsReady()=true;
    Cable flex;
    for(float hold:{0.f,.35f,.6f,1.f,0.f}){
        for(int i=0;i<300;++i){
            props::Scene scene;
            scene.writingDesk(flex,hold,{38932,-1280,49019},street::pi,false,0,nullptr);
            auto grip=scene.mesh[2].transform;
            CHECK(norm(flex.x[18]-(grip.centre-grip.x*46))<.01f);
            for(int j=1;j<18;++j){
                V p=flex.x[j];
                CHECK(std::isfinite(squared(p)));
                CHECK(std::fabs(p.z-48720)>=188 || p.y<=-1709);
                if(hold>0 && p.y>-1870)
                    CHECK(norm(horizontal(p-V{38932,-1280,49019}))>=105.95f);
            }
        }
        CHECK(flex.still>=15);
    }
    props::Scene desk;
    V wrist{11,-8,4};
    desk.writingDesk(flex,1,{38932,-1280,49019},street::pi,false,0,&wrist);
    auto handset=desk.mesh[2].transform;
    CHECK(norm(handset.centre+handset.x*43-wrist-V{38892,-1984,49028})<.02f);
    V delta{};
    CHECK(market::push({14336,2560,51100},111,delta) && delta.z==-84 && !delta.x);
    CHECK(!market::push({14336,1800,51100},111,delta));
    market::Square s;
    auto floor=[](V,V,float& h){h=2560;return true;};
    auto advance=[&](float x,float z,bool foot=true){s.tick({x,2560,z},foot,floor);};
    advance(13225,49000);
    advance(13225,49100);
    CHECK(!s.hits && !s.steps);
    advance(13225,49200);
    CHECK(s.hits==1 && s.awake==1);
    for(int k=0;k<180;++k)advance(13225,49200);
    auto bin=s.world.body(0);
    CHECK(bin && bin->asleep() && !s.steps && bin->p.z>49450);
    if(bin){
        CHECK(std::fabs(bin->p.y+bin->support(market::galvanised)-2560)<1);
        CHECK(std::fabs(std::sin(bin->angle))>.9f);
    }
    CHECK(!s.strike({{13400,1000,50350},{13400,1000,50500},0,385,932,932,1200}));
    CHECK(s.strike({{14336,2560,50100},{14336,2560,50300},0,385,932,932,1200}));
    CHECK(s.hits==9);
    props::Scene scene;s.draw(scene);
    CHECK(scene.count==44 && scene.shadowCount==2);
    for(int k=0;k<240;++k)advance(13225,49200);
    CHECK(!s.awake && !s.steps);
    int dropped=0;
    for(int i=2;i<s.world.count;++i)if(auto f=s.world.body(i)){
        if(f->p.y>2500)++dropped;
        CHECK(f->p.y<=2529 && f->asleep());
    }
    CHECK(dropped>=4);
    for(int k=0;k<239;++k)advance(38912,48720);
    CHECK(s.world.active==9);
    advance(38912,48720);
    CHECK(s.world.active==0);
    advance(13225,49450);
    CHECK(s.world.active==0);
    Body l,r;
    l.p={-20,0,0};r.p={20,0,0};l.v={30,0,0};r.quiet=12;
    collide(l,market::fruit,r,market::fruit);
    CHECK(!r.asleep() && r.v.x>l.v.x && norm(l.p-r.p)>=63);
    std::printf("%s\n",errors?"FAIL":"ALL PASS");
    return errors?1:0;
}
