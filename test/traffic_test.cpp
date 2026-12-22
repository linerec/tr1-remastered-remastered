#include "../src/street_traffic.h"
#include "../src/junctions.h"
using namespace trmod::street;
int main() {
    int fails=0;
    auto check=[&](bool ok,const char* name) {
        if (!ok) ++fails;
        std::printf("%s %s\n",ok?"PASS":"FAIL",name);
    };
    {
        namespace j=trmod::junctions;
        bool safe=true;
        for (int tick=0;tick<780;++tick) {
            int lamps=j::mask(tick);
            if ((lamps&7)==j::green && (lamps>>3)!=j::red) safe=false;
            if ((lamps>>3)==j::green && (lamps&7)!=j::red) safe=false;
        }
        check(safe && j::aspect(239)==4 && j::aspect(240)==2 && j::aspect(330)==1 &&
              j::aspect(735)==3 && j::aspect(780)==4,"no conflicting greens, amber and red-amber");
        for (int model:{137,138,139}) {
            Pose p{33*1024,2560,96*1024,0};
            RoadMotion motor;
            motor.speed=124;
            int timer=0;
            for(int t=0;t<85;++t){
                int distance=j::gap(p.x,p.z,p.yaw,spec(model).front,motor.speed,1250-j::offset(34,104)+t);
                p.z+=motor.advance(p,model,{},124,distance,timer,false,false);
            }
            check(!motor.speed && std::abs(p.z+spec(model).front-(104*1024-3480))<35 &&
                  j::gap(p.x,p.z,0,spec(model).front,0,1560-j::offset(34,104))<0,
                  "queue behind the stop bar, release on green");
        }
    }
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
    check(approachDoor(800,120,358,45,0) && approachDoor(-800,120,358,45,12) &&
          !approachDoor(50,1020,358,45,0) && !approachDoor(550,0,358,45,54) &&
          !approachDoor(550,0,358,45,-36),"takeover needs a door and a near stop");
    check(approachDoor(1170,760,358,45,26,true) && !approachDoor(1170,760,358,45,26) &&
          !approachDoor(670,280,358,45,45,true) && !approachDoor(20,740,358,45,0,true),
          "occupied door gets wider reach at crawling speed only");
    {
        bool stops=true,waits=true,rolls=true;
        for(int model:{137,138,139}){
            RoadMotion m;
            m.speed=124;
            int timer=0;
            Pose car{},ped{0,0,4300,0};
            const auto b1=spec(model);
            for(int i=0;i<180;++i) {
                const int prev=m.speed;
                car.z+=m.advance(car,model,ped,124,-1,timer,true,true);
                stops &= prev-m.speed<=9 && ped.z-car.z>b1.front+240;
            }
            stops &= m.speed==0 && ped.z-car.z<=b1.front+360;
            ped.x=b1.door;
            for(int i=0;i<75;++i)waits &= m.advance(car,model,ped,124,-1,timer,true,true)==0;
            ped.z=car.z+b1.seat;
            for(int i=0;i<90;++i)waits &= m.advance(car,model,ped,124,-1,timer,true,true)==0;
            ped.x=4200;
            for(int i=1;i<=15;++i)rolls &= m.advance(car,model,ped,124,-1,timer,true,true)==4*i;
        }
        check(stops && waits && rolls,"brake for a pedestrian, wait through the walk to the door, roll away");
        RoadMotion rush;
        rush.speed=100;
        int timer=0;
        check(rush.advance({},137,{0,0,1130,0},100,-1,timer,true,true)>=90,
              "stepping into fast traffic cannot stop its momentum instantly");
        check(rollingYaw(1200,-21000,0)==1200 && rollingYaw(0,16000,20)==150 &&
              int16_t(rollingYaw(32760,-32760,100)-32760)==16,"steering requires rolling, including angle wrap");
        check(leadDistance({},137,{0,0,2900,0},138)==590 &&
              leadDistance({},137,{2140,0,2900,0},138)<0 &&
              leadDistance({},137,{0,0,2900,pi},138)<0,"queue only behind traffic in the same lane");
        RoadMotion queue;
        bool still=true;
        for(int i=0;i<240;++i)still &= queue.advance({},137,{},113,220,timer,false,false)==0;
        check(still,"a blocked queue stays put beyond the pedestrian turnaround timeout");
        RoadView view{0,0,0,1};
        check(!view.hidden(0,120000) && !view.hidden(8000,-500) && view.hidden(0,-18000) &&
              !RoadView{}.hidden(0,-18000) && roadDemand(5000)==4 && roadDemand(21000)==3 &&
              roadDemand(51000)==1,"reduce distant traffic only behind the eye, keep local circuits busy");
    }
    bool sequence=true;
    for(int tick=0;tick<=handoverTicks;++tick){
        const auto a1=exchange(tick,1),b1=exchange(tick,-1);
        const int f=exchange_frame(tick,36,56);
        sequence &= f>=36 && f<=56 && (tick==0 || f>=exchange_frame(tick-1,36,56)) &&
                    a1.driverDoor>=0 && a1.driverDoor<=1 && b1.riderBack==0;
        if(tick>=15 && tick<=25)sequence &= a1.riderBack>=330 && a1.driverDoor==1;
    }
    check(sequence && exchange(38,1).driverDoor==1 && exchange(38,-1).driverDoor==0 &&
          exchange(38,1).riderBack==0 && exchange_frame(38,36,56)==56,
          "driver crosses while the door is open and the player stands clear");
    check(damage(80,118)<damage(80,182) && damage(80,182)<damage(80,139) &&
          damage(80,139)<damage(80,138),"mass orders bicycle, motorcycle, saloon and bus");
    check(!swept(a,b,118,310,0,410,h) && swept(a,b,182,310,0,410,h) &&
          swept(a,b,118,0,0,590,h) && !swept(a,b,118,0,600,590,h),
          "cycle sweep is narrower than motorcycle, with vertical separation");
    check(!bumper(a,b,118,{210,0,220,0},h,12) &&
          !bumper(a,{0,0,10,0},118,{0,0,520,0},h,12) &&
          bumper(a,{0,0,20,0},118,{0,0,530,0},h,12) &&
          !bumper(a,{0,0,20,0},118,{0,0,530,0},h),
          "pedestrians ignore parallel and creeping bikes but take light closing hits");
    if (!fails) std::puts("ALL PASS");
    return fails;
}
