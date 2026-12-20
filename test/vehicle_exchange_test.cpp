#include "../src/vehicle_exchange.h"
using namespace trmod::motionkit;
int main(){
    int fails=0;
    using namespace trmod::street;
    if(pairedEntry(138,1,241,true) || pairedEntry(139,-1,241,true) ||
       pairedEntry(137,1,-1,true) || pairedEntry(139,1,249,true) ||
       pairedEntry(139,1,241,false) || !pairedEntry(139,1,241,true) ||
       !pairedEntry(137,1,248,true))++fails;
    Frame invalid{};
    if(reachDriver(invalid,{},sampleExchange(17,139))>=0 ||
       leaveSeat(invalid,{},sampleExchange(17,139))>=0)++fails;
    if(roadGrade(0,0,[](float,float){return 9999.f;}).valid ||
       roadGrade(0,0,[](float x,float){return x>768?256.f:0.f;}).valid ||
       roadGrade(0,0,[](float x,float z){return x>768 && z<0?64.f:0.f;}).valid)++fails;
    // One actor is tilted by the vehicle item, the other by its pose.
    // Reconstruct both ankles in the same horizontal frame.
    Rig rig{};
    rig.n=15;
    const uint8_t joints[]={0,1,2,3,4,5,6,8,9,10,11,12,13,14};
    const Bone bones[]={{},{0,-42,20,0},{1,0,220,0},{2,0,220,0},
        {0,42,20,0},{4,0,220,0},{5,0,220,0},
        {0,0,-186,0},{7,95,-72,0},{8,0,122,0},{9,0,116,0},
        {7,-95,-72,0},{11,0,122,0},{12,0,116,0},{7,0,-107,0}};
    std::memcpy(rig.joint,joints,sizeof(joints));
    std::memcpy(rig.bones,bones,sizeof(bones));
    for(float slope:{-.25f,0.f,.25f}){
        auto plane=[&](float x,float z){return slope*(x+.36f*z);};
        const float pitch=-std::atan(.36f*slope);
        const float roll=std::atan(slope*std::cos(pitch));
        const auto road=roadGrade(pitch,roll,plane);
        if(!road.valid || norm(road.car.y-road.down())>.001f)++fails;
        const auto clearance=[&](V p){return (road.height(p)-p.y)*road.down().y;};
        auto k=sampleExchange(19,139);
        Frame rider{};
        rider.n=15;
        rider.root[0]=610; rider.root[1]=-385; rider.root[2]=-95;
        if(reachDriver(rider,rig,k,road)<0)++fails;
        for(int foot:{3,6})
            if(std::fabs(clearance(road.car*joint(rider,rig,foot))-52)>4)++fails;
        k=sampleExchange(25,139);
        k.driver.origin.y=road.height(k.driver.origin);
        Frame driver{};
        driver.n=15;driver.root[1]=-225;
        if(leaveSeat(driver,rig,k,road)<0 ||
           std::fabs(clearance(k.driver.world(joint(driver,rig,6)))-55)>4)++fails;
        // Suspended chassis pitched differently from the walking surface.
        const auto patch=roadGrade(pitch*.8f,roll*.8f,plane);
        V goal{741,-52,-287};
        goal.y+=patch.lift(goal);
        if(std::fabs(clearance(patch.car*goal)-52)>.01f)++fails;
    }
    for(int model:{137,139}){
        auto last=sampleExchange(0,model);
        if(last.driver.origin.x!=156 || last.hold || last.clear || last.door)++fails;
        for(int t=1;t<=exchangeEnd;++t){
            auto k=sampleExchange(float(t),model);
            const auto p=k.driver.world(k.driver.local(k.grip));
            if(norm(p-k.grip)>.01f || norm(k.driver.origin-last.driver.origin)>56)++fails;
            if(k.hold>.3f && k.door<.99f)++fails;
            if(norm(supportOffset(k)-supportOffset(last))>35)++fails;
            if(t>=16 && t<=21 && (k.hold!=1 || k.door!=1))++fails;
            if(t<=19 && k.rise>0)++fails;
            if(t>=17 && t<=35){
                // Closed-to-open travel is complete. Allow for a gloved
                // hand beyond the wrist, including the outer door corner.
                const V hinge{326,0,345}, axis{.9063078f,0,-.4226183f};
                V delta=freeWrist(k)-hinge;
                delta.y=0;
                const float along=std::fmax(0.f,std::fmin(432.f,dot(delta,axis)));
                if(k.brace<.99f || norm(delta-axis*along)<96.f)++fails;
            }
            if(k.driver.origin.x>=400 && k.driver.origin.x<730 && k.clear<.95f)++fails;
            if(k.door<last.door || k.hold<0 || k.hold>1)++fails;
            last=k;
        }
        const auto box=trmod::street::spec(model);
        if(norm(supportOffset(last))>0 || last.clear || last.hold || last.driver.yaw || last.door!=1 ||
           last.driver.origin.x!=box.door+300 || last.driver.origin.z!=box.seat+311)++fails;
    }
    std::printf("%s (%d failed)\n",fails?"FAIL":"ALL PASS",fails);
    return fails;
}
