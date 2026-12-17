#include "../src/home_motion.h"
#include "../src/get_up.h"
#include <cstdio>
#include <cstring>

using namespace trmod;
using namespace street;
static int failures;
static void check(bool ok,const char* label) {
    if (!ok) {
        std::printf("FAIL %s\n",label);
        ++failures;
    }
}

int main() {
    int eye[]={26112,2075,42800};
    check(!inDrawRange(eye,26112,2560,173872),"remote pedestrian wrapping across the market");
    check(!inDrawRange(eye,eye[0]+90000,2075,eye[2]-90000),"distance along a diagonal");
    check(inDrawRange(eye,26112,2560,43200),"nearby person remains visible");
    eye[2]=173450;
    check(inDrawRange(eye,26112,2560,173872),"same pedestrian visible in the north");
    check(inDrawRange(nullptr,100000,0,170000),"before the first view");
    Rig rig{};
    rig.n=16;
    const uint8_t map[]={0,1,2,3,4,6,7,9,10,11,12,13,14,15};
    const Bone bones[]={{},{0,-42,20,0},{1,0,185,0},{2,0,192,0},
        {0,42,20,0},{4,0,95,0},{5,0,90,0},{6,0,192,0},
        {0,0,-186,0},{8,95,-72,0},{9,0,122,0},{10,0,116,0},
        {8,-95,-72,0},{12,0,122,0},{13,0,116,0},{8,0,-107,0}};
    std::memcpy(rig.joint,map,sizeof(map));
    std::memcpy(rig.bones,bones,sizeof(bones));
    Frame idle{};
    idle.n=rig.n;
    idle.root[1]=-443;
    Frame a=idle,b=idle;
    a.rot[0]=1000u<<10;
    b.rot[0]=24u<<10;
    blend(a,a,b,.5f);
    check(norm(decode(a.rot[0]).z-V{0,0,1})<.01f,"short arc across yaw wrap");
    a.rot[0]=(256u<<20)|(700u<<10)|200;
    b.rot[0]=(258u<<20)|(700u<<10)|200;
    blend(a,a,b,.5f);
    check(dot(decode(a.rot[0]).z,decode(b.rot[0]).z)>.999f,"near vertical pitch");
    for (int leg=0;leg<2;++leg) {
        Frame f=idle;
        const V start=ankle(rig,idle,leg);
        const V target=start+V{12,-48,60};
        check(plant(rig,f,leg,target) && norm(ankle(rig,f,leg)-target)<4,"ankle including spacers");
        check(norm(ankle(rig,f,1-leg)-ankle(rig,idle,1-leg))<.01f,"opposite leg unchanged");
        check(plant(rig,f,leg,{0,9000,0}) && ankle(rig,f,leg).y<0,"leg cannot stretch");
        check(!plant(rig,f,leg,{NAN,0,0}),"invalid target");
    }
    motion::Foot foot;
    V old{};
    for (int i=0;i<80;++i) {
        Pose p{0,0,20.f*i,0};
        V raw{0,-46,0};
        foot.update(p,raw,-46,0,true,true);
        if (i<3) check(norm(motion::world(p,raw+foot.shift)-foot.pin)<1,"stance holds in world");
        check(norm(foot.shift-old)<=30,"release without a snap");
        old=foot.shift;
    }
    motion::Pace pace;
    float left=180;
    for (int i=0;i<60;++i) {
        float v=pace.advance(25,left);
        if (i==0) check(v>0 && v<25,"gradual start");
        check(v<=left && v<=25,"stop at waypoint");
        left-=v;
    }
    check(left==0 && pace.speed==0,"at rest");
    motion::Actor actor;
    auto flat=[](V) { return 0.f; };
    const float soles[]={-46,-46};
    auto step=[&](float z,int clip,int x,float impact=0.f) {
        auto f=idle;
        f.root[0]=int16_t(x);
        actor.pose(rig,f,{0,0,z,0},clip,4,8,soles,true,impact,flat);
        return f;
    };
    actor.stride({},3,7,30,20);
    step(0,3,0);
    check(actor.stride({0,0,15,0},3,7,30,20)==7.5f,"no phase loss at first step");
    step(15,3,0);
    check(actor.pitch.value==0,"spawn at speed");
    auto f=step(30,4,80);
    check(f.root[0]>0 && f.root[0]<80,"first transition sample");
    for (int i=0;i<3;++i) f=step(30,4,80);
    check(f.root[0]==80,"transition ends on time");
    check(step(1000,3,0).root[0]==0,"teleport clears history");
    check(step(1000,3,0,100).root[1]>idle.root[1],"landing compression");
    for (int i=0;i<40;++i) f=step(1000,3,0);
    check(f.root[1]==idle.root[1],"landing settles");
    Body body;
    body.startPose(rig,idle,{1,0,56,1},0);
    for (int i=0;i<100;++i) body.step([](V&,V) {return 0.f;});
    body.pose(rig);
    V points[27];
    Mat rotations[27];
    Frame tucked=idle;
    get_up_detail::tuck(tucked,rig,{0,0,1},.50f,1.f);
    get_up_detail::fkFloor(tucked,rig,points,rotations);
    for (int j : {2,5}) {
        const V shin=points[rig.joint[j+1]]-points[rig.joint[j]];
        check(shin.z<-180 && std::fabs(shin.y)<30,"shins fold before transferring weight to the feet");
    }
    float first=get_up_detail::fkFloor(body.out,rig,points,rotations);
    float last=get_up_detail::fkFloor(idle,rig,points,rotations);
    for (int i=0;i<=35;++i) {
        float t=i/35.f;
        get_up(f,body.out,idle,rig,t);
        float floor=get_up_detail::fkFloor(f,rig,points,rotations);
        check(std::fabs(floor-(first+(last-first)*t*t*(3-2*t)))<1,"ground during recovery");
    }
    check(!std::memcmp(&f,&idle,bytes(idle.n)),"return to idle");
    if (!failures) std::puts("ALL PASS");
    return failures?1:0;
}
