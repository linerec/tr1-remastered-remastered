// The last word on her legs (GRACE.md), on the fifteen world-space pieces, y down.
//  guard: no pose has both knees deeply bent and thrown outwards. The boots and the hips stay; the knees swing in about the line between them.
//  Only where that is not enough, with the boots very wide, the boots come in as well.
//  swim: a frog's kick becomes a dolphin's. The game's own beat stays: how far the thighs are drawn up and the knees bent is taken over in
//  part, the spreading hardly at all, and the toes are pointed.
#pragma once
#include "joint_limits.h"

namespace trmod { namespace grace {
using joint_limits::degree;
using joint_limits::bound;
struct Legs { float bend[2], out[2], frog; };
inline Legs legs(const posture::Joint* j) {
    Legs l{};
    for (int h=0;h<2;++h) {
        const posture::Joint* a=j+(h ? posture::ThighR : posture::ThighL);
        const street::V t=unit(a[1].p-a->p),s=unit(a[2].p-a[1].p);
        l.bend[h]=std::acos(bound(dot(t,s),-1,1))/degree;
        l.out[h]=std::asin(bound((h ? 1.f : -1.f)*dot(t,j[0].r.x),-1,1))/degree;
    }
    const float apart=(std::min)(l.out[0],l.out[1]);
    l.frog=apart>6 ? (std::min)(l.bend[0],l.bend[1])/90*(apart-6)/20 : 0;
    return l;
}
constexpr float kFrog=.2f;
// True when something had to be moved.
inline bool guard(posture::Joint* j) {
    const Legs l=legs(j);
    if (l.frog<=kFrog) return false;
    const float most=6+kFrog*20*90/(std::min)(l.bend[0],l.bend[1]);           // what the bend allows: the same as it is where the rule begins to bind
    for (int h=0;h<2;++h) {
        if (l.out[h]<=most) continue;
        posture::Joint* a=j+(h ? posture::ThighR : posture::ThighL);
        const float sign=h ? 1.f : -1.f;
        const street::V upper=a[1].p-a->p,lower=a[2].p-a[1].p,line=upper+lower;
        const float u=norm(upper),v=norm(lower),d=norm(line);
        if (u<1 || v<1 || d<1) continue;
        const street::V axis=line*(1/d),out=j[0].r.x*sign;
        const float along=dot(upper,axis),high=std::sqrt((std::max)(0.f,u*u-along*along));
        const street::V away=joint_limits::flat(out,axis);
        const float reach=norm(away);
        if (high<2 || reach<.1f) continue;
        const street::V e=away*(1/reach),was=unit(joint_limits::flat(upper,axis),j[0].r.z);
        street::V fore=joint_limits::flat(was,e);
        if (norm(fore)<.05f) fore=joint_limits::flat(joint_limits::flat(j[0].r.z,axis),e);
        fore=unit(fore,j[0].r.z);
        // Straight ahead and a little within is as far as a knee is taken.
        const float c=bound((u*std::sin(most*degree)-along*dot(axis,out))/(high*reach),-.17f,dot(was,e));
        const street::V pole=e*c+fore*std::sqrt((std::max)(0.f,1-c*c));
        const street::V mid=axis*along+pole*high,right=unit(cross(pole,axis))*-1.f;
        a->r=joint_limits::orient(a->r,upper*(1/u),mid*(1/u),right);
        a[1].r=joint_limits::orient(a[1].r,lower*(1/v),(line-mid)*(1/v),right);
        a[1].p=a->p+mid;
        // Boots set so wide that the knees alone cannot mend it: the whole leg comes in as far as is still wanting.
        const street::V t=mid*(1/u);
        const float still=std::sin(most*degree);
        if (dot(t,out)<=still) continue;
        const street::V level=joint_limits::flat(t,out);
        const float plain=norm(level);
        if (plain<.02f) continue;
        const street::Mat in=street::swing(t,out*still+level*(std::sqrt(1-still*still)/plain));
        a->r=in*a->r; a[1].r=in*a[1].r;
        a[1].p=a->p+in*mid; a[2].p=a->p+in*line;
    }
    return true;
}
struct Kick { float thigh=.36f,knee=.42f,spread=.14f,toes=66,rest=4; };       // parts of what the game has, and degrees
inline void swim(posture::Joint* j,float blend,const Kick& k={}) {
    using street::V;
    const street::Mat p=j[0].r;
    for (int h=0;h<2;++h) {
        posture::Joint* a=j+(h ? posture::ThighR : posture::ThighL);
        const float sign=h ? 1.f : -1.f;
        const V upper=a[1].p-a->p,lower=a[2].p-a[1].p;
        const float u=norm(upper),v=norm(lower);
        if (u<1 || v<1) continue;
        const V t=upper*(1/u);
        const auto less=[&](float x,float to) { return x*(1+(to-1)*blend); };
        const float flex=std::atan2(dot(t,p.z),dot(t,p.y)),wide=std::asin(bound(sign*dot(t,p.x),-1,1));
        const float bend=std::acos(bound(dot(t,lower)*(1/v),-1,1));
        const float f=less(flex,k.thigh),w=less(wide,k.spread),b=less(bend,k.knee)+k.rest*degree*blend;
        const V now=p.x*(sign*std::sin(w))+p.y*(std::cos(w)*std::cos(f))+p.z*(std::cos(w)*std::sin(f));
        // The knee opens in the plane of the thigh and the way her hips face.
        const V plain=joint_limits::side(p.z*std::cos(f)-p.y*std::sin(f),now);
        const V was=joint_limits::side(t*dot(t,lower)-lower,t);                 // where this knee points in the game's pose
        const V fore=unit(joint_limits::flat(plain*blend+was*(1-blend),now),plain);
        const V shin=now*std::cos(b)-fore*std::sin(b);
        const V right=unit(cross(fore,now),p.x)*-1.f;
        a->r=joint_limits::orient(a->r,t,now,right);
        a[1].r=joint_limits::orient(a[1].r,lower*(1/v),shin,right);
        a[1].p=a->p+now*u;
        a[2].p=a[1].p+shin*v;
        const V ahead=unit(cross(right,shin),fore);
        const V toe=ahead*std::cos(k.toes*degree)+shin*std::sin(k.toes*degree);
        const street::Mat foot{right,cross(toe,right),toe};
        a[2].r=blend>=1 ? foot : joint_limits::orient(a[2].r,a[2].r.z,unit(a[2].r.z*(1-blend)+toe*blend,toe),right);
    }
}
} }
