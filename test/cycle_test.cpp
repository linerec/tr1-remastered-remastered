#include "../src/cycle_sim.h"
#include "../src/pose_bank.h"
#include <cstdio>

using namespace trmod;
static int failures=0;
static void check(bool ok,const char* name){
    if (!ok){std::printf("FAIL %s\n", name);++failures;}
}
struct Flat : bike::World {
    bike::Ground at(float,float,float) override {return {};}
    bool solid(float,float,float,float*,float*) override {return false;}
};
float jump(int duration){
    Flat w;
    bike::State s;
    bike::place(s,w,0,0,0,0,cycle::axle);
    cycle::Hop hop;
    for(int i=0;i<duration;++i) check(!hop.update(s,true,true) && s.ground(),"charge on ground");
    check(hop.update(s,false,true) && !s.ground(),"jump on release");
    float high=0;
    for(int i=0;i<60;++i) {
        if (!s.ground()) check(!hop.update(s,i%2==1,true),"no double jump");
        bike::step(s,{},w,cycle::tuning(),0);
        if (-s.y()>high) high=-s.y();
    }
    check(s.gr && s.gf && s.y()==0,"land on both wheels");
    return high;
}
int main(){
    float small=jump(2), tall=jump(18);
    check(small>60 && tall>small && tall>320 && tall==jump(55),"bounded charge");
    cycle::Hop hop;
    bike::State s;
    hop.update(s,true,true);
    hop.update(s,true,false);
    check(!hop.update(s,false,true) && s.ground(),"cancel on menu");
    poses::Library lib;
    FILE* fp=nullptr;
    if (tmpfile_s(&fp)!=0 || !fp) return 1;
    uint32_t header[]={0x31544f4d,2345,1};
    struct Record {char name[48];uint16_t rig,n,count;int16_t contact;uint32_t loop;};
    Record entry{"spar.guard",7,15,2,-1,1};
    auto write=[&](){
        rewind(fp);
        fwrite(header,1,sizeof(header),fp);
        fwrite(&entry,1,sizeof(entry),fp);
        street::Frame f{};
        f.n=15;
        fwrite(&f,1,80,fp);
        f.root[1]=32;
        fwrite(&f,1,80,fp);
        rewind(fp);
    };
    write();
    check(lib.read(fp,2345),"valid motion bank");
    auto clip=lib.find(7,"spar.guard");
    check(clip && !lib.find(8,"spar.guard") && !lib.find(7,"spar.cross"),"key by rig and name");
    check(clip && clip->sample(1.5f).root[1]==16 && clip->at(6).root[1]==0,"loop and blend");
    rewind(fp);
    check(!lib.read(fp,2300),"wrong level");
    entry.contact=2;
    write();
    check(!lib.read(fp,2345) && lib.find(7,"spar.guard")==clip,"reject bad contact atomically");
    entry.contact=-1;
    entry.n=28;
    write();
    check(!lib.read(fp,2345),"invalid rig");
    fclose(fp);
    if (!failures) std::puts("ALL PASS");
    return failures ? 1 : 0;
}
