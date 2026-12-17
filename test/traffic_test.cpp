#include "../src/street_traffic.h"
using namespace trmod::street;
int main() {
    int fails=0;
    auto check=[&](bool ok,const char* name) {
        if (!ok) ++fails;
        std::printf("%s %s\n",ok?"PASS":"FAIL",name);
    };
    Pose a{}, b{0,0,110,0};
    Contact h{};
    check(bumper(a,b,137,{0,0,1140,0},h) && h.speed==110,"moving bumper contact");
    check(!bumper(a,b,137,{0,0,-1060,0},h),"receding rear");
    check(!bumper(a,b,137,{491,0,501,0},h),"parallel passing car");
    check(!bumper(a,b,137,{0,512,1140,0},h),"different floors");
    check(!bumper(a,a,137,{0,0,1030,0},h),"parked car");
    check(!bumper(a,b,137,{0,0,1240,0},h),"clear gap");
    check(bumper(a,{0,0,-72,0},137,{0,0,-1100,0},h),"reverse");
    check(!injury(12,137,false) && injury(90,137,false)>injury(67,137,false) &&
          injury(90,138,false)>injury(90,137,false) && injury(90,137,true)<injury(90,137,false),
          "speed, bus mass, cabin protection");
    check(overlap(a,spec(138),{1250,0,0,pi/2},spec(137)) &&
          !overlap(a,spec(138),{1500,0,0,pi/2},spec(137)) &&
          !overlap(a,spec(138),{0,-1024,0,pi/2},spec(137)),"cross traffic footprint");
    // The old 0.88-block patrol radius stopped this cab before the exact test.
    const Pose wagonPose{23328,2560,105050,0};
    const Pose cab{24690,2560,105408,-pi/2}, next{24598,2560,105408,-pi/2};
    check(!overlap(cab,spec(137),wagonPose,spec(140)) &&
           overlap(next,spec(137),wagonPose,spec(140)) &&
           injury(92,137,true)==51,"cab meets driver door in one tick");
    Pose approach=cab;
    approach.x+=92;
    const auto side=rideBounds(140);
    check(!overlap(approach,spec(137),wagonPose,side) && overlap(cab,spec(137),wagonPose,side),
          "traffic brakes before pinning the side probes");
    bool canLeave=true;
    for (int dz=0;dz<1900;++dz) {
        const auto p=relative(approach,wagonPose.x+spec(140).width-sillInset,wagonPose.z+dz);
        canLeave &= gap(spec(137),p)>=probeRadius;
    }
    check(canLeave,"drive away parallel to a stopped cab");
    Impact impact;
    check(!impact.begin(0) && impact.begin(30) && !impact.begin(40),"one injury per impact");
    impact.impulse(h);
    check(impact.dz<0 && impact.shift==13,"momentum direction");
    if (!fails) std::puts("ALL PASS");
    return fails;
}
