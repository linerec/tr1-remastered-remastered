#pragma once
#include <algorithm>
#include "joint_limits.h"

namespace trmod { namespace lamp {
// A flare sample is expressed in chest axes and arm lengths, so the
// wrist target follows the current shoulder even in a different outfit.
inline bool solve(posture::Joint* a,street::Mat chest,float blend,street::V sample={}){
    using street::V;
    const V upper=a[1].p-a[0].p,lower=a[2].p-a[1].p;
    const float u=norm(upper),v=norm(lower);
    if(u<10 || v<10)return false;
    const V goal=norm(sample)>.2f?chest*sample*(u+v):chest.z*((u+v)*.73f)-chest.x*58-chest.y*((u+v)*.34f);
    const V line=(upper+lower)*(1-blend)+goal*blend;
    const V axis=unit(line,chest.z);
    const float d=std::clamp(norm(line),std::abs(u-v)+3,(u+v)*.984f);
    const float along=(u*u-v*v+d*d)/(2*d);
    const V pole=joint_limits::side(chest.y-chest.x*.37f-chest.z*.28f,axis);
    const V mid=axis*along+pole*sqrtf((std::max)(0.f,u*u-along*along));
    const V first=unit(mid),second=unit(axis*d-mid),hinge=unit(cross(pole,axis));
    a[0].r=joint_limits::orient(a[0].r,unit(upper),first,hinge);
    a[1].r=joint_limits::orient(a[1].r,unit(lower),second,hinge);
    a[2].r=street::swing(a[2].r.y,second)*a[2].r;
    a[1].p=a[0].p+mid;
    a[2].p=a[0].p+axis*d;
    joint_limits::limb(a,0,chest);
    return true;
}
} }
