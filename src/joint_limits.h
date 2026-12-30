// Last pass on the fifteen world-space pieces, Y down. Call
// trmod::joint_limits::mend(j) after FK and IK. The wrist and ankle
// pivots stay fixed unless the two bones are completely folded or straight.
#pragma once
#include "posture.h"

namespace trmod { namespace joint_limits {
using posture::Joint;
using street::V;
using street::Mat;
constexpr float degree=street::pi/180;
constexpr int start[4]={11,8,1,4}; // PLAY order

inline V flat(V v,V n) { return v-n*dot(v,n); }
inline V perpendicular(V n) {
    return unit(cross(n,std::fabs(n.x)<.7f ? V{1,0,0} : V{0,1,0}));
}
inline float bound(float v,float a,float b) { return v<a ? a : v>b ? b : v; }
inline V side(V v,V n) { return unit(flat(v,n),perpendicular(n)); }
inline float angle(V a,V b,V n) {
    return std::atan2(dot(cross(a,b),n),dot(a,b));
}
// The bind offsets are not exactly vertical. Match their own long axis
// and the projection of local X, without stretching or introducing shear.
inline Mat axes(V x,V y) {
    const V z=unit(cross(x,y),perpendicular(y));
    return {cross(y,z),y,z};
}
inline Mat orient(Mat r,V old,V now,V x) {
    return axes(x,now)*axes(r.x,old).inv()*r;
}

inline void limb(Joint* j,int i,Mat chest) {
    const bool arm=i<2;
    const float sign=arm ? 1.f : -1.f;
    const V upper=j[1].p-j->p, lower=j[2].p-j[1].p;
    const float a=norm(upper), b=norm(lower);
    if (a<1 || b<1) return;
    const V u=upper*(1/a), v=lower*(1/b);
    const V line=upper+lower, axis=unit(line,u);
    const V back=side(chest.z*(-sign),axis);
    const V hinge=side(j->r.x,u)*sign;
    // Preserve the captured plane on a good bend. Near extension infer
    // it from the upper bone rather than amplifying sub-pixel noise.
    const V expected=unit(cross(axis,hinge),back);
    const V bend=flat(upper,axis);
    // At rest the bind offsets alone put the middle joint a few
    // percent off the centreline. Do not interpret this as axial twist.
    const float trust=posture::soft((norm(bend)/a-.05f)/.10f);
    V pole=unit(bend,expected);
    if (dot(pole,expected)<-.6f) pole=expected;
    pole=unit(pole*trust+expected*(1-trust),expected);
    if (arm && dot(axis,chest.y)>.62f && dot(axis,chest.z)<.55f) {
        const float limit=94.5f*degree;
        const float t=angle(back,pole,axis);
        if (std::fabs(t)>limit) pole=posture::spin(axis,bound(t,-limit,limit))*back;
    }
    // Two degrees short of a singularity leaves a measurable signed plane
    // even in the packed data. The other end stops before bone overlap.
    const float c=bound(dot(u,v),-.9659258f,.9993908f);
    const float d=std::sqrt((a-b)*(a-b)+2*a*b*(1+c));
    const float x=(a*a-b*b+d*d)/(2*d);
    const float h=a*b*std::sqrt(1-c*c)/d;
    const V mid=axis*x+pole*h;
    const V first=unit(mid), second=unit(axis*d-mid);
    const V right=unit(cross(pole,axis))*sign;
    j->r=orient(j->r,u,first,right);
    j[1].r=orient(j[1].r,v,second,right);
    j[1].p=j->p+mid;
    j[2].p=j->p+axis*d;
    Mat& end=j[2].r;
    if (arm) {
        const float turn=std::acos(bound(dot(second,end.y),-1,1));
        if (turn>84*degree) {
            const V k=unit(cross(end.y,second),right);
            end=posture::spin(k,turn-84*degree)*end;
        }
    } else {
        const V forward=unit(cross(right,second),pole);
        const V toe=flat(end.z,second);
        const float t=angle(forward,toe,second), limit=49*degree;
        const V aim=posture::spin(second,bound(t,-limit,limit))*forward;
        // On a vertical surface the toe can lie almost parallel to the
        // shin. Keep a measurable projection without tipping the sole.
        const float along=bound(dot(end.z,second),-.998f,.998f);
        const V z=aim*std::sqrt(1-along*along)+second*along;
        const Mat turned=posture::spin(second,bound(t,-limit,limit)-t)*end;
        end=street::swing(turned.z,z)*turned;
    }
}
inline void mend(Joint* j) {
    for (int i=0;i<4;++i) limb(j+start[i],i,j[7].r);
}
} }
