#include "../src/contact_ik.h"
#include <limits>

using namespace trmod::street;
using trmod::motionkit::Goals;
using trmod::motionkit::joint;
using trmod::motionkit::solve;

int main() {
    int failures=0;
    auto check=[&](bool ok,const char* label){
        if (!ok) { ++failures; std::printf("FAIL %s\n",label); }
    };
    Rig r{};
    r.n=17;
    const uint8_t map[]={0,1,2,3,4,5,6,8,10,11,13,14,15,16};
    const Bone bones[]={{},{0,-42,20,0},{1,0,185,0},{2,0,192,0},
        {0,42,20,0},{4,0,185,0},{5,0,192,0},
        {0,0,-186,0},{7,95,-72,0},{8,0,72,0},{9,0,50,0},{10,0,116,0},
        {7,0,-16,0},{12,-95,-56,0},{13,0,122,0},{14,0,116,0},{7,0,-107,0}};
    std::memcpy(r.joint,map,sizeof(map));
    std::memcpy(r.bones,bones,sizeof(bones));
    Frame idle{};
    idle.n=int16_t(r.n);
    idle.root[0]=100;
    idle.root[1]=-443;
    idle.root[2]=60;
    Frame pose=idle;
    check(solve(pose,r,{}) && !std::memcmp(&pose,&idle,sizeof(pose)),"zero influence");
    Goals g{};
    g.chest={300,-720,410}; g.gaze={530,-690,310};
    g.chestWeight=g.gazeWeight=1;
    for (int side=0;side<2;++side) {
        float sign=side?-1.f:1.f;
        g.arm[side]={joint(idle,r,7+3*side)+V{30,65,148},{100+sign*400,-310,0},1};
        g.leg[side]={joint(idle,r,3+3*side)+V{5,-45,50},{100,-240,600},1};
    }
    check(solve(pose,r,g),"simultaneous contacts");
    check(!std::memcmp(idle.root,pose.root,sizeof(idle.root)) && pose.rot[0]==idle.rot[0],"root unchanged");
    check(decode(pose.rot[7]).z.x>.35f && pose.rot[16]!=0,"chest and head engaged");
    for (int side=0;side<2;++side) {
        check(norm(joint(pose,r,9+3*side)-g.arm[side].target)<3,"wrist contact after chest turn");
        check(norm(joint(pose,r,3+3*side)-g.leg[side].target)<3,"foot plant");
        check(joint(pose,r,2+3*side).z>150,"knee bends forwards");
        const int hip=1+side*3;
        check((decode(pose.rot[hip])*decode(pose.rot[hip+1])*decode(pose.rot[hip+2])).y.y>.999f,
              "planted foot stays level");
    }
    g={};
    V a=joint(idle,r,7);
    g.arm[0]={a+V{0,0,9000},a+V{0,0,1000},1};
    pose=idle;
    check(solve(pose,r,g) && norm(joint(pose,r,9)-a-V{0,0,238})<2,"maximum reach with collinear pole");
    g.arm[0].weight=.5f;
    pose=idle;
    check(solve(pose,r,g) && joint(pose,r,9).z>a.z+120 && joint(pose,r,9).z<a.z+200,"partial reach");
    g.arm[0]={a,a,1};
    pose=idle;
    check(solve(pose,r,g) && norm(joint(pose,r,9)-a)<9,"minimum reach");
    g.arm[1].weight=1;
    g.arm[1].target.y=std::numeric_limits<float>::quiet_NaN();
    pose=idle;
    check(!solve(pose,r,g) && !std::memcmp(&pose,&idle,sizeof(pose)),"transactional failure");
    Rig bad=r;
    bad.bones[10].parent=10;
    check(!solve(pose,bad,{}) && norm(joint(pose,bad,8))==0,"cycle rejected");
    bad=r; bad.joint[4]=27;
    check(!solve(pose,bad,{}),"out of bounds joint");
    bad=r; bad.bones[5].parent=1;
    check(!solve(pose,bad,{}),"wrong chain");
    bad=r; bad.bones[11].y=0;
    g.arm[1].weight=0;
    check(!solve(pose,bad,g),"zero length forearm");
    if (!failures) std::puts("ALL PASS");
    return failures;
}
