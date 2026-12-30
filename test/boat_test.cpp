#include "../src/boat_sim.h"
#include "../src/boat_course.h"
#define NOMINMAX
#include "../src/boat_kept.h"
#include "../src/boat_frame.h"
#include <cstdio>
#include <cmath>
#include <cassert>
#include <random>
using namespace trmod::boat;
struct Sea:Lake {
    float edge=1.e6f,beach=1.e6f;
    bool ramp=false,rough=false;
    Water at(float x,float z) override {
        Water a;
        if(rough) { a.height=.32f*std::sin(.71f*z); a.dz=.2272f*std::cos(.71f*z); }
        if(ramp && z>0 && z<6) { a.ramp=true; a.height=z*.28f; a.dz=.28f; }
        if(z>beach) { a.depth=.31f-.04f*(z-beach); a.sand=true; }
        return a;
    }
    bool wall(float x,float z,float r,float& dx,float& dz) override {
        if(std::abs(x-edge)>=r) return false;
        dx=edge+(x<edge?-r:r)-x; dz=0; return true;
    }
};
int main() {
    Hull cross;
    cross.x=497*block; cross.z=216*block+.1f;
    assert(yellow.crossed(cross.x,cross.z-.2f,cross));
    assert(!yellow.crossed(cross.x,cross.z+.2f,cross));
    cross.x=505*block;
    assert(!yellow.crossed(cross.x,cross.z-.2f,cross));
    for(int k=0;k<3;++k) {
        Trial race;
        auto& c=courses[k];
        for(int i=0;i<c.count;++i) {
            auto m=c.marks[i];
            cross.x=m.u*block+.2f*m.fx; cross.z=m.v*block+.2f*m.fz;
            assert(race.update(cross.x-.4f*m.fx,cross.z-.4f*m.fz,cross)==(i==c.count-1?k:-1));
        }
        assert(race.run<0 && race.elapsed==c.count-1);
    }
    Logbook logbook;
    logbook.loan=1; logbook.lamps=1; logbook.best[1]=1215;
    logbook.check=logbook.sum();
    std::vector<uint8_t> bytes(sizeof logbook);
    std::memcpy(bytes.data(),&logbook,sizeof logbook);
    assert(Logbook::inspect(bytes)==trmod::kept::Whole);
    wchar_t root[MAX_PATH],tmp[MAX_PATH];
    assert(GetEnvironmentVariableW(L"LOCALAPPDATA",root,MAX_PATH));
    assert(GetEnvironmentVariableW(L"TEMP",tmp,MAX_PATH) && !wcscmp(root,tmp));
    auto path=std::wstring(root)+L"\\boat-test.bin";
    assert(trmod::kept::write(path,&logbook,sizeof logbook));
    assert(trmod::kept::write(path,&logbook,9));
    int repaired=0;
    assert(trmod::kept::read(path,bytes,512,Logbook::inspect,&repaired)==trmod::kept::Good);
    assert(repaired==1 && !memcmp(bytes.data(),&logbook,sizeof logbook));
    bytes[12]^=8;
    assert(Logbook::inspect(bytes)==trmod::kept::Broken);
    bytes[4]=2;
    assert(Logbook::inspect(bytes)==trmod::kept::Later);
    bytes.resize(7);
    assert(Logbook::inspect(bytes)==trmod::kept::Broken);
    Hull moored;
    moored.x=berthX; moored.z=berthZ;
    moored.yaw=berthYaw;
    assert(reach(moored,339.15f*block,.45f,252.67f*block,false));
    auto side=aboard(moored,-1.9f,.45f,0),stern=aboard(moored,0,.1f,-4.1f);
    assert(reach(moored,side.x,side.y,side.z,false) && !reach(moored,side.x,2.25f,side.z,false));
    assert(reach(moored,stern.x,stern.y,stern.z,true) && !reach(moored,side.x,0,side.z,true));
    Sea w;
    Hull s;
    int t20=0; float peak=0;
    for(int i=1;i<=360;++i) {
        step(s,w,1,0);
        if(!t20 && s.speed>=20) t20=i;
        if(s.pitch>peak) peak=s.pitch;
    }
    auto fast=s;
    float start=s.z;
    for(int i=0;i<500;i++) step(s,w,0,0);
    std::printf("20 in %.2fs, top %.2f, hump %.2f, trim %.2f, coast %.2f\n",t20*dt,fast.speed,peak*57.3f,fast.pitch*57.3f,s.z-start);
    std::fflush(stdout);
    assert(t20>=135 && t20<=165 && fast.speed>24.9f && fast.speed<=25.01f);
    assert(peak>.092f && peak<.11f && fast.pitch>.034f && fast.pitch<.053f);
    assert(s.speed==0 && s.z-start>60 && s.z-start<70);
    s=fast;
    for(int i=0;i<240;i++) step(s,w,-1,0);
    assert(s.speed<-3.95f && s.speed>=-4 && s.z-start<45);
    for(float v:{12.f,25.f}) {
        s=fast; s.speed=v;
        for(int i=0;i<18;++i) step(s,w,v>20?1.f:.53f,1);
        float rad=s.speed/s.turn;
        std::printf("turn %.0f radius %.2f heel %.1f slip %.1f\n",v,rad,s.roll*57.3f,s.slip*57.3f);
        assert(s.roll>.22f && s.roll<.35f && s.slip<-.08f && (v<20?rad<16:rad>32));
        float slip=s.slip;
        for(int j=0;j<10;j++) step(s,w,0,1);
        assert(s.slip<slip);
    }
    s=fast; w.ramp=true; s.z=-1;
    float height=0,slap=0;
    for(int i=0;i<80;i++) {
        step(s,w,1,0);
        if(s.y>height) height=s.y;
        if(s.slap>slap) slap=s.slap;
    }
    assert(height>3 && slap>.5f);
    w.ramp=false; s=fast; w.beach=s.z;
    for(int i=0;i<40;i++) step(s,w,1,0);
    std::printf("jump %.2f slap %.2f sand %.2f\n",height,slap,s.z-w.beach);
    std::fflush(stdout); assert(s.speed==0 && s.z-w.beach<9);
    for(int i=0;i<135;i++) step(s,w,-1,0);
    assert(!s.sand);
    w.beach=1.e6f; w.edge=0;
    for(int i=1;i<1800;++i) {
        s=fast; s.yaw=i*.00174532925f; s.speed=30; s.x=-4;
        for(int j=0;j<32;++j) {
            step(s,w,1,0);
            assert(s.x<0 && fits(s,w));
        }
    }
    Wash wash;
    for(int i=0;i<50;++i) { wash.add(fast); }
    assert(std::abs(wash.at(fast.x+6,fast.z))>.005f);
    float dx,dz;
    assert(clearance(fast,fast.x,fast.z+8,3,dx,dz)>6);
    std::mt19937 gen(79);
    w.rough=true;
    int jumps=0;
    for(int i=0;i<20000;++i) {
        step(s,w,(gen()%141)*.01f-.4f,(gen()%201)*.01f-1);
        jumps+=s.slap>0;
        assert(std::isfinite(s.x+s.z+s.y+s.speed+s.yaw+s.pitch+s.roll+s.rpm+s.vy+s.slip));
    }
    std::printf("1799 angles, 20000 rough steps, %d landings\n",jumps);
}
