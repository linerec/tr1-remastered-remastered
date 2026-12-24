#include "../src/home_props.h"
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
    // The table in the cafe: everything on its top and before her, whichever way the house stands.
    for(double yaw:{0.,130.5,310.54}){
        const auto seat=stage_set::Frame::of(15315,2370,573293,yaw);
        props::Scene t;
        t.lounge(3,seat);t.counter(true,true,seat);
        CHECK(t.meshes==5 && t.count==2 && t.broadcast==3);
        for(int i=0;i<t.meshes;++i){
            const auto& p=t.mesh[i].transform;
            const V d=p.centre-V{seat.x,seat.y,seat.z};
            const float ahead=dot(d,props::vec(seat.ahead())),right=dot(d,props::vec(seat.right()));
            CHECK(ahead>660 && ahead<950 && std::fabs(right)<520 && d.y<=-props::tableTop);
            CHECK(std::fabs(dot(p.x,p.y))<1e-3f && std::fabs(dot(p.x,p.z))<1e-3f);
        }
        for(float ms:{0.f,1500.f,2300.f,3000.f}){
            props::Scene c;
            c.cheque(ms,seat);
            CHECK(c.count==1);
            const V d=c.parts[0].centre-V{seat.x,seat.y,seat.z};
            if(ms==3000.f)CHECK(std::fabs(dot(d,props::vec(seat.right()))-225.3f)<.1f && std::fabs(dot(d,props::vec(seat.ahead()))-788.5f)<.1f && std::fabs(-d.y-399)<.1f);
        }
    }
    std::printf("%s\n",errors?"FAIL":"ALL PASS");
    return errors?1:0;
}
