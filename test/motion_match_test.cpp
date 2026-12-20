#include "../src/motion_match.h"
using namespace trmod;

int main() {
    int fails=0;
    auto check=[&](bool pass,const char* name){
        std::printf("%s %s\n",pass?"PASS":"FAIL",name);
        if (!pass) ++fails;
    };
    motionkit::MotionMatch<street::Frame> search{};
    street::Frame from{};
    from.n=15;
    from.root[1]=-440;
    from.rot[0]=512u<<10;
    motionkit::MotionSample now{}, prev{};
    now.forward.z=-1;
    now.foot[0].x=-32;
    now.foot[1].x=32;
    prev=now;
    prev.root.z=-12;
    prev.foot[1].z=-22;
    search.observe(from,prev);
    search.observe(from,now);
    auto sample=[&](int k, motionkit::MotionSample& out){
        out=now;
        if (k==13) {
            out.root.z=12;
            out.foot[1].z=22;
        }
        return true;
    };
    check(search.choose(11,18,30,sample) && search.selected==12,"match trajectory and support foot");
    auto wrong=now;
    wrong.foot[0].z=84;
    check(search.cost(wrong,wrong)>search.cost(now,now),"reject flipped stance");
    street::Frame target{};
    target.n=15;
    target.root[0]=180;
    target.root[1]=-400;
    target.bounds[2]=-990;
    for (int i=1;i<=8;++i) {
        auto f=target;
        search.transition(f);
        if (i==1)check(street::decode(f.rot[0]).z.z<-.95f && f.root[1]<-435 &&
                     f.bounds[2]-f.root[1]==-590 && f.root[0]==180,"blend yaw and height, keep horizontal motion");
        if (i==8)check(!std::memcmp(&f,&target,sizeof(f)),"exact end of transition");
    }
    int hi=0,lo=100;
    check(search.choose(3,10,20,[&](int j,motionkit::MotionSample& out){
        if (j<lo) lo=j;
        if (j>hi) hi=j;
        out=now;
        return true;
    }) && lo==1 && hi==7 && search.selected==3,"bounded search stays ahead of door key");
    check(!search.choose(11,18,30,[&](int,motionkit::MotionSample& out){
        out=now;
        out.root.x=260;
        return true;
    }) && search.lead(11)==11,"no large correction");
    check(!search.choose(11,18,18,sample) && !search.choose(0,0,0,sample),"invalid contact and missing clip");
    search={};
    check(!search.choose(11,18,30,sample),"discard previous action on reset");
    if (!fails) std::puts("ALL PASS");
    return fails;
}
