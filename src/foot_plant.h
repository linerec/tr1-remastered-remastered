// Solve a leg in actor space. The named joints can have pivot spacers
// between them. Only the thigh, shin and ankle have their rotations changed.
#pragma once
#include "street_ragdoll.h"

namespace trmod { namespace street {
namespace leg_ik {
struct Chain {
    int a,b,c;
    Mat parent[3],global[3];
    V p[3];
    bool read(const Rig& rig,const Frame& frame,int side) {
        if (side<0 || side>1 || frame.n!=rig.n || rig.n<7 || rig.n>27) return false;
        const auto j=rig.joint+1+3*side;
        a=j[0]; b=j[1]; c=j[2];
        if (!a || a>=b || b>=c || c>=rig.n) return false;
        int path[27],count=0;
        for (int k=c;k>0;) {
            path[count++]=k;
            const int prev=rig.bones[k].parent;
            if (prev<0 || prev>=k) return false;
            k=prev;
        }
        V pos{float(frame.root[0]),float(frame.root[1]),float(frame.root[2])};
        Mat m=decode(frame.rot[0]);
        int found=0;
        while (count) {
            const int k=path[--count];
            const Bone bone=rig.bones[k];
            pos=pos+m*V{float(bone.x),float(bone.y),float(bone.z)};
            const Mat prev=m;
            m=m*decode(frame.rot[k]);
            if (k==j[found]) {
                p[found]=pos;
                parent[found]=prev;
                global[found++]=m;
            }
        }
        return found==3;
    }
};
}
inline V ankle(const Rig& rig,const Frame& frame,int side) {
    leg_ik::Chain k;
    return k.read(rig,frame,side)?k.p[2]:V{};
}
inline bool plant(const Rig& rig,Frame& frame,int side,V goal) {
    leg_ik::Chain k;
    if (!k.read(rig,frame,side)) return false;
    V upper=k.p[1]-k.p[0],lower=k.p[2]-k.p[1],line=goal-k.p[0];
    float a=norm(upper),b=norm(lower),d=norm(line);
    if (a<2 || b<2 || d<1 || !std::isfinite(d)) return false;
    V axis=line*(1.f/d);
    d=std::fmin(a+b-.02f,std::fmax(std::fabs(a-b)+.1f,d));
    const float along=(d*d+a*a-b*b)/(2*d);
    const float bend=std::sqrt(std::fmax(0.f,a*a-along*along));
    V old=unit(upper+lower,axis);
    V pole=upper-old*dot(old,upper);
    // A straight knee has no stable plane. Bias it towards local forward.
    V facing=k.parent[0].z;
    if (std::fabs(dot(axis,facing))>.95f) facing=k.parent[0].y;
    const V forward=unit(facing-axis*dot(facing,axis));
    const float toward=dot(pole,forward);
    if (toward<6) pole=pole+forward*(6-toward);
    V plane=unit(pole-axis*dot(axis,pole),unit(forward-axis*dot(axis,forward)));
    V knee=axis*along+plane*bend;
    Mat thigh=swing(upper,knee),shin=swing(lower,axis*d-knee);
    frame.rot[k.a]=encode(k.parent[0].inv()*thigh*k.global[0]);
    frame.rot[k.b]=encode((thigh*k.parent[1]).inv()*shin*k.global[1]);
    frame.rot[k.c]=encode((shin*k.parent[2]).inv()*k.global[2]);
    return true;
}
} }
