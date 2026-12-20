// Contact goals and poles are points in actor space, including the animated
// pelvis translation. Positive Y points down. The caller owns root motion.
#pragma once
#include "street_ragdoll.h"

namespace trmod { namespace motionkit {

struct Goals {
    struct Goal {
        street::V target{}, pole{};
        float weight=0;
    };
    Goal arm[2]{}, leg[2]{};
    street::V chest{}, gaze{};
    float chestWeight=0, gazeWeight=0;
};

namespace contact_detail {
using namespace street;

inline bool valid(const Frame& f,const Rig& r) {
    if (r.n<14 || r.n>27 || f.n!=r.n || r.joint[0]!=0) return false;
    for (int k=1;k<r.n;++k)
        if (r.bones[k].parent<0 || r.bones[k].parent>=k) return false;
    // Only spacer pivots may intervene between semantic joints.
    int named[27]{};
    for (int j=1;j<14;++j) {
        int k=r.joint[j];
        if (!k || k>=r.n || named[k]) return false;
        named[k]=j;
    }
    for (int j=1;j<14;++j) {
        int k=r.bones[r.joint[j]].parent;
        while (k && !named[k]) k=r.bones[k].parent;
        if (named[k]!=((j-1)%3 ? j-1 : 0)) return false;
    }
    return true;
}

struct Skeleton {
    V p[27];
    Mat w[27];
    void read(const Frame& f,const Rig& r,int last) {
        p[0]={float(f.root[0]),float(f.root[1]),float(f.root[2])};
        w[0]=decode(f.rot[0]);
        for (int k=1;k<=last;++k) {
            const Bone& b=r.bones[k];
            p[k]=p[b.parent]+w[b.parent]*V{float(b.x),float(b.y),float(b.z)};
            w[k]=w[b.parent]*decode(f.rot[k]);
        }
    }
};

inline float limit(float x,float bound) {
    return std::fmax(-bound,std::fmin(bound,x));
}
inline bool finitePoint(V v) { return std::isfinite(dot(v,v)); }

// Keep the source tilt and roll. Limit the correction in the joint's own
// coordinates so a target behind the actor cannot turn the neck backwards.
inline void look(Frame& f,const Skeleton& s,int k,V target,float weight,float yaw,float pitch) {
    V d=s.w[k].inv()*(target-s.p[k]);
    if (norm(d)<1.f) return;
    const float h=limit(std::atan2(d.x,d.z),yaw)*std::fmin(1.f,weight);
    const float v=limit(std::atan2(d.y,std::hypot(d.x,d.z)),pitch)*std::fmin(1.f,weight);
    const V dir{std::sin(h)*std::cos(v),std::sin(v),std::cos(h)*std::cos(v)};
    f.rot[k]=encode(decode(f.rot[k])*swing({0,0,1},dir));
}

inline uint32_t weighted(uint32_t original,Mat desired,float t) {
    using namespace street::blend_detail;
    if (t>=1.f) return encode(desired);
    return encode(quatToMat(slerpQuat(matToQuat(decode(original)),matToQuat(desired),t)));
}

inline bool limb(Frame& f,const Rig& r,const Skeleton& s,int start,const Goals::Goal& g) {
    if (!std::isfinite(g.weight)) return false;
    if (g.weight<=0.f) return true;
    if (!finitePoint(g.target) || !finitePoint(g.pole)) return false;
    const int i=r.joint[start], j=r.joint[start+1], k=r.joint[start+2];
    const V upper=s.p[j]-s.p[i], lower=s.p[k]-s.p[j], line=g.target-s.p[i];
    const float a=norm(upper), b=norm(lower);
    if (a<1.f || b<1.f) return false;
    const V axis=unit(line,unit(upper+lower,unit(upper)));
    const auto flatten=[&](V v){return v-axis*dot(axis,v);};
    // A collinear pole has no bend plane. Reuse the pose's bend, then a
    // conventional knee-forward or elbow-down direction for a straight chain.
    V plane=flatten(g.pole-s.p[i]);
    if (norm(plane)<1.f) plane=flatten(upper);
    if (norm(plane)<1.f) plane=flatten(start<7?s.w[0].z:s.w[0].y);
    if (norm(plane)<.001f) plane=flatten(std::fabs(axis.x)<.7f?V{1,0,0}:V{0,0,1});
    const float d=std::fmax(std::fabs(a-b)+.1f,std::fmin(a+b-.05f,norm(line)));
    const float along=(d*d+(a-b)*(a+b))/(2.f*d);
    const V bend=axis*along+unit(plane)*std::sqrt(std::fmax(0.f,a*a-along*along));
    const Mat first=swing(upper,bend), second=swing(lower,axis*d-bend);
    const Mat upperLocal=s.w[r.bones[i].parent].inv()*first*s.w[i];
    const Mat lowerLocal=(first*s.w[r.bones[j].parent]).inv()*second*s.w[j];
    f.rot[i]=weighted(f.rot[i],upperLocal,g.weight);
    f.rot[j]=weighted(f.rot[j],lowerLocal,g.weight);
    // Preserve the planted foot's orientation. A hand follows the forearm
    // so the grip continues along the wrist after retargeting.
    if (start<7) {
        const Mat footLocal=(second*s.w[r.bones[k].parent]).inv()*s.w[k];
        f.rot[k]=weighted(f.rot[k],footLocal,g.weight);
    }
    return true;
}
} // namespace contact_detail

inline street::V joint(const street::Frame& f,const street::Rig& r,int semantic) {
    if (semantic<0 || semantic>=14 || !contact_detail::valid(f,r)) return {};
    contact_detail::Skeleton s;
    s.read(f,r,r.joint[semantic]);
    return s.p[r.joint[semantic]];
}

inline bool solve(street::Frame& f,const street::Rig& r,const Goals& g) {
    using namespace contact_detail;
    if (!valid(f,r) || !std::isfinite(g.chestWeight) || !std::isfinite(g.gazeWeight) ||
        (g.chestWeight>0 && !finitePoint(g.chest)) || (g.gazeWeight>0 && !finitePoint(g.gaze))) return false;
    street::Frame pose=f;
    Skeleton s;
    s.read(pose,r,r.n-1);
    if (g.chestWeight>0) {
        // Nearest shared shoulder pivot, including rigs with clavicle spacers.
        int a=r.joint[7], b=r.joint[10];
        while (a!=b) {
            if (a>b) a=r.bones[a].parent;
            else b=r.bones[b].parent;
        }
        if (a) {
            look(pose,s,a,g.chest,g.chestWeight,.64f,.39f);
            s.read(pose,r,r.n-1);
        }
    }
    if (g.gazeWeight>0) look(pose,s,r.joint[13],g.gaze,g.gazeWeight,1.06f,.58f);
    for (int side=0;side<2;++side) {
        if (!limb(pose,r,s,7+3*side,g.arm[side]) || !limb(pose,r,s,1+3*side,g.leg[side])) return false;
    }
    f=pose;
    return true;
}
} } // namespace trmod::motionkit
