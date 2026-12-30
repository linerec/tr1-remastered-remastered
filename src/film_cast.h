// Other human figures of the sets. Their local X runs down each limb
// towards the hand or foot. The bind was mirrored in films/pour.py.
#pragma once
#include "film_contact.h"
#include "film_model.h"

namespace trmod { namespace filmcast {
using namespace posture;
using filmmodel::M34;
inline V point(const M34& a) { return {a.m[0][3],a.m[1][3],a.m[2][3]}; }
inline Mat axes(const M34& a) {
    const auto column=[&](int k) { return V{a.m[0][k],a.m[1][k],a.m[2][k]}; };
    return {column(0),column(1),column(2)};
}
inline M34 place(Mat r,V p) {
    return {{{r.x.x,r.y.x,r.z.x,p.x},{r.x.y,r.y.y,r.z.y,p.y},{r.x.z,r.y.z,r.z.z,p.z}}};
}
// The same fifteen pieces, in the order used by the retargeter. An
// extra piece (cuff, coat, shoe) follows its original carrier rigidly.
struct Rig {
    const char* name;
    int part[15], extras, follows[22];
};
inline const Rig* rig(const std::string& name) {
    static constexpr Rig rigs[] = {
        {"PUNK1",{0,1,2,3,4,5,6,7,11,12,13,8,9,10,14},0,{}},
        {"MERCENARY3",{0,10,11,12,13,14,15,1,6,7,8,3,4,5,2},1,{9,8}},
        {"MERCENARY2",{0,9,10,11,12,13,14,1,6,7,8,3,4,5,2},0,{}},
        {"WINSTON",{0,6,8,9,1,3,4,12,13,14,15,19,20,21,25},11,{2,3,7,8,5,4,10,9,11,0,16,15,17,15,18,15,22,21,23,21,24,12}},
        {"PLAYER_2_CUT3",{0,9,11,12,13,15,16,1,5,6,7,2,3,4,8},2,{10,9,14,13}}
    };
    for (const auto& r:rigs) if (name==r.name) return &r;
    return nullptr;
}
inline V reflect(V a) { return {a.x,-a.y,a.z}; }
inline Mat reflect(Mat a) { return {reflect(a.x),reflect(a.y)*-1,reflect(a.z)}; }
inline bool unpack(const Rig& r,const std::vector<M34>& w,Joint* j) {
    for (int k=0;k<15;++k) {
        const size_t i=size_t(r.part[k])+1;
        if (i>=w.size()) return false;
        j[k]={reflect(point(w[i]))*434,reflect(axes(w[i]))};
    }
    return true;
}
inline void player(const Rig& r,std::vector<M34>& w) {
    Joint j[15];
    if (!unpack(r,w,j)) return;
    filmcontact::limits(j);
    M34 change[26];
    for (int k=0;k<15;++k) {
        const int i=r.part[k];
        auto& old=w[size_t(i)+1];
        const auto m=place(reflect(j[k].r),reflect(j[k].p)*(1.f/434));
        change[i]=m*filmmodel::inverse(old);
        old=m;
    }
    for (int k=0;k<r.extras;++k) {
        const size_t i=size_t(r.follows[2*k])+1;
        if (i<w.size()) w[i]=change[r.follows[2*k+1]]*w[i];
    }
}
// The mean planes of strong bends in the mirrored takes (limbs.hinges).
inline V hinge(int k) {
    const float y=k==7 ? .55f : k==15 ? -.55f : k==22 ? -.21f : .21f;
    return {0,y,std::sqrt(1-y*y)};
}
inline void figure(M34* w,bool grips) {
    using joint_limits::degree;
    const Mat chest=axes(w[3]), head=axes(w[5]);
    const float neck=filmcontact::degrees(chest.inv()*head);
    if (neck>80) w[5]=place(filmcontact::blend_turn(chest,head,80/neck),point(w[5]));
    for (int k : {7,15,22,26}) {
        const bool arm=k<22;
        const V s=point(w[k]),e=point(w[k+1]),t=point(w[k+2]);
        const float a=norm(e-s),b=norm(t-e);
        if (a<.01f || b<.01f) continue;
        const V u=unit(e-s),v=unit(t-e),line=unit(t-s,u);
        const V h=axes(w[k])*hinge(k);
        const float c=joint_limits::bound(dot(u,v),-.9659258f,.9993908f);
        const float d=std::sqrt(a*a+b*b+2*a*b*c), x=(a*a-b*b+d*d)/(2*d);
        const V pole=unit(cross(line,h),joint_limits::perpendicular(line));
        V first=line*x+pole*std::sqrt(std::fmax(0.f,a*a-x*x)), second=line*d-first;
        if (arm) {
            const V down=unit(point(w[0])-point(w[4]),{0,-1,0});
            const float lift=std::acos(joint_limits::bound(dot(down,unit(first)),-1,1));
            if (lift>172*degree) {
                const Mat turn=spin(unit(cross(first,down),h),lift-172*degree);
                first=turn*first; second=turn*second;
            }
        }
        const V normal=unit(cross(first,second),h);
        const Mat upper=street::basis(normal,unit(first))*street::basis(h,u).inv();
        w[k]=place(upper*axes(w[k]),s);
        w[k+1]=place(street::swing(v,second)*axes(w[k+1]),s+first);
        Mat turn;
        if (arm) {
            const V fingers=unit(point(w[k+3])-t), fore=unit(second);
            const float bend=std::acos(joint_limits::bound(dot(fore,fingers),-1,1));
            if (bend>80*degree) turn=spin(unit(cross(fingers,fore),normal),bend-80*degree);
        }
        const V end=s+first+second;
        if (arm && grips) {
            M34& grip=w[k==7 ? 30 : 31];
            grip=place(turn*axes(grip),end+turn*(point(grip)-t));
        }
        for (int i=k+2;i<=k+(arm ? 6 : 3);++i)
            w[i]=place(turn*axes(w[i]),end+turn*(point(w[i])-t));
    }
}
// A horizontal grip has no azimuth when the fingers point straight down.
// Keep the centre in the hand, and transport the last turn by the short arc.
struct Turn {
    Mat last;
    float at=-1;
    Mat follow(Mat now,float ms) {
        const float dt=ms-at;
        if (at>=0 && dt>=0 && dt<250) {
            const float angle=filmcontact::degrees(last.inv()*now);
            if (angle>dt*.195f && angle>.001f) now=filmcontact::blend_turn(last,now,dt*.195f/angle);
        }
        at=ms;
        return last=now;
    }
};
} }
