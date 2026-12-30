// Her right palm on the handle of a lever. The tick says where the handle is, the picture bends the arm to it, so
// the two cannot part whatever height the lever hangs at. The body keeps the original clip.
#pragma once
#include <mutex>
#include "joint_limits.h"
#include "posture_play.h"

namespace trmod { namespace palm {
struct Link {
    std::mutex lock;
    street::V goal{};           // in the level's units
    float weight=0, gap=0;      // gap: the worst of this pull, for the log
};
inline Link& link() { static Link l; return l; }
inline void hold(street::V goal,float weight) {
    auto& l=link();
    const std::lock_guard<std::mutex> hold(l.lock);
    if (l.weight<=0) l.gap=0;
    l.goal=goal; l.weight=weight;
}
inline void lay(uint8_t* item) {
    using street::V;
    auto& l=link();
    const std::lock_guard<std::mutex> hold(l.lock);
    if (l.weight<=0 || !item || item!=both::lara_item()) return;
    posture::Joint j[posture::Pieces];
    if (!posture::read(item,j)) return;
    constexpr float reach=27;               // wrist to palm, as the lamp is held
    const auto* pos=reinterpret_cast<const int32_t*>(item+::tr1::ITEM_POS_X);
    const V goal=l.goal-V{float(pos[0]),float(pos[1]),float(pos[2])};
    auto* a=j+joint_limits::start[1];
    const auto chest=j[posture::Chest].r;
    const V upper=a[1].p-a[0].p, lower=a[2].p-a[1].p;
    const float u=norm(upper), v=norm(lower);
    if (u<10 || v<10) return;
    const V from=a[2].p+a[2].r.y*reach;
    const V want=from+(goal-from)*l.weight;
    V wrist=want-a[2].r.y*reach;
    for (int turn=0;turn<3;++turn) {        // the hand follows the forearm, so the wrist is found with it
        const V axis=unit(wrist-a[0].p,chest.z);
        const float d=joint_limits::bound(norm(wrist-a[0].p),std::fabs(u-v)+3,(u+v)*.985f);
        const float along=(u*u-v*v+d*d)/(2*d);
        const V pole=joint_limits::side(chest.y+chest.x*.45f-chest.z*.2f,axis);
        const V mid=axis*along+pole*std::sqrt((std::max)(0.f,u*u-along*along));
        const V second=unit(axis*d-mid), hinge=unit(cross(pole,axis),a[0].r.x);
        a[0].r=joint_limits::orient(a[0].r,unit(a[1].p-a[0].p),unit(mid),hinge);
        a[1].r=joint_limits::orient(a[1].r,unit(a[2].p-a[1].p),second,hinge);
        a[2].r=street::swing(a[2].r.y,second)*a[2].r;
        a[1].p=a[0].p+mid;
        a[2].p=a[0].p+axis*d;
        wrist=want-a[2].r.y*reach;
    }
    joint_limits::limb(a,1,chest);
    posture::write(item,j);
    if (l.weight>.99f) l.gap=(std::max)(l.gap,norm(a[2].p+a[2].r.y*reach-goal));
}
} }
