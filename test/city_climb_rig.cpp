// JOY climb. In the optional street survey compile this instead of
// city_climb.cpp so that the test sees the same private dress function.
#ifdef CLIMB_DETAIL_TEST
#include "lara_moves_rig.h"
#include "../src/city_climb.cpp"

namespace trmod::city::climb {
#include "../src/city_climb_pose.inl"

float knee_angle(const Motion& actor,int phase,float& minSpan,float& error,Point* joints) {
    using namespace moves::detail;
    Motion a=actor;
    a.load.gather=phase==1;
    a.load.sink=phase==0 ? 0.f : phase==1 ? (a.move==Wall ? 38.f : 31.f) : 61.6f;
    const Point base=a.stance.anchor;
    const auto local=[&](float* v,Point pt) {
        const Point d=pt-base;
        v[0]=dot(d,right(a.face)); v[1]=-d.y; v[2]=dot(d,a.face);
    };
    moves::Want w;
    w.move=a.move==Hang ? moves::LedgeIdle : moves::WallIdle;
    w.normal[2]=-1;
    w.held=uint8_t(a.effort.plants.fixed|a.effort.plants.support);
    for (int i=0;i<2;++i) local(w.hand[i],a.effort.plants.point[i]);
    dress(a,w,local);
    // Use the same FK, joint cones and ball-of-foot offset as the game.
    // Keep the rig live between samples, including during clip changes.
    static Pose pose;
    static bool warm=false;
    if (!warm) {
        for (int k=1;k<15;++k) pose.j[k].p=pose.j[parent[k]].p+measured.bone[k];
        warm=true;
    }
    moves::want(w);
    tick(measured,pose,{},0);
    if (joints) for (int k=0;k<7;++k) {
        const V pt=pose.j[k].p;
        joints[k]=base+right(a.face)*pt.x-lift(pt.y)+a.face*pt.z;
    }
    float largest=0;
    for (int i=0;i<2;++i) if (w.held&(4<<i)) {
        const auto j=pose.j+limb[2+i];
        const V leg=j[1].p-j->p;
        const V ball=contact(pose,2+i);
        minSpan=(std::min)(minSpan,norm(ball-pose.j[0].p));
        error=(std::max)(error,moves::tells().reach[2+i]);
        const float outward=leg.x*(i ? 1.f : -1.f);
        // How far the thigh leaves the plane of a leg that goes straight to the wall. A knee turned in by a few
        // degrees is a climber's; one that points away from the wall is broken.
        const float open=std::atan2(std::fabs(outward),std::hypot(leg.y,leg.z))*57.29578f;
        largest=(std::max)(largest,leg.z<0 ? 180.f : outward<0 ? open*1.5f : open);
    }
    return largest;
}
}
#endif
