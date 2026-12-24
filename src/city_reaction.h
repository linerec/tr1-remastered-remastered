// Short-lived, citizen-owned responses. Combat time is in 30 Hz controls,
// geometry is in metres, +x the subject's anatomical right, +y up, +z ahead.
#pragma once
#include <cmath>
#include <cstdint>
#include <algorithm>

namespace trmod { namespace reaction {
enum Zone : uint8_t { Miss, Head, Chest, Belly, LeftArm, RightArm, LeftLeg, RightLeg };
inline bool leg(Zone z) { return z==LeftLeg || z==RightLeg; }
inline bool arm(Zone z) { return z==LeftArm || z==RightArm; }
inline int side(Zone z) { return z==LeftArm || z==LeftLeg ? -1 : arm(z)||leg(z)?1:0; }
struct V { float x,y,z; };
inline V operator+(V a,V b) { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
inline V operator-(V a,V b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
inline V operator*(V a,float f) { return {a.x*f,a.y*f,a.z*f}; }
inline float dot(V a,V b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
inline float unit(float a) { return (std::min)(1.f,(std::max)(0.f,a)); }
inline float ease(float a) { a=unit(a); return a*a*(3.f-2.f*a); }
struct Hit { Zone zone=Miss; float distance=1e5f; };
// Ray versus a finite cylinder with two rounded ends. Compare the first entry
// into each solid, not the distance of each pedestrian's feet from the camera.
inline void capsule(Hit& hit,Zone part,V o,V d,V a,V b,float radius) {
    const V line=b-a,from=o-a;
    const float len=dot(line,line),along=dot(line,d),base=dot(line,from);
    const float A=len-along*along,B=len*dot(from,d)-along*base,C=len*(dot(from,from)-radius*radius)-base*base;
    auto accept=[&](float t){if(t>.01f && t<hit.distance) hit={part,t};};
    const float disc=B*B-A*C;
    if(A>1e-6f && disc>=0){
        const float t=(-B-std::sqrt(disc))/A,h=base+t*along;
        if(h>=0 && h<=len)accept(t);
    }
    for(V p:{a,b}){
        const V w=o-p;
        const float u=dot(w,d),k=u*u-dot(w,w)+radius*radius;
        if(k>=0)accept(-u-std::sqrt(k));
    }
}
struct Shape {
    float height=1.74f, lean=0, bend=0, stride=0;
    float reach[2]={};
};
// Approximate moving bones (no GPU readback). Distinguish the leading hand
// from the ribcage and leave real gaps either side of the neck and between legs.
inline Hit trace(V origin,V direction,float yaw,const Shape& s) {
    Hit h;
    const float length=std::sqrt(dot(direction,direction));
    if(!(length>.0001f) || !(s.height>0))return h;
    const float sn=std::sin(yaw),cs=std::cos(yaw);
    auto local=[&](V p)->V{return {p.x*cs-p.z*sn,p.y,p.x*sn+p.z*cs};};
    const float scale=s.height/1.74f;
    const V o=local(origin)*(1/scale),d=local(direction)*(1/length);
    auto test=[&](Zone zone,V a,V b,float r){capsule(h,zone,o,d,a,b,r);};
    const V neck={0,1.60f-s.bend,s.lean+.03f};
    test(Head,neck,neck+V{0,.024f,0},.124f);
    test(Chest,{0,1.22f-s.bend*.6f,s.lean*.55f},{0,1.328f-s.bend,s.lean},.169f);
    test(Belly,{0,.924f,0},{0,1.065f-s.bend*.34f,s.lean*.32f},.152f);
    for(int k=0;k<2;++k) {
        const float sign=k?1.f:-1.f,step=s.stride*sign,r=unit(s.reach[k]);
        const Zone legSide=k?RightLeg:LeftLeg,armSide=k?RightArm:LeftArm;
        const V knee={sign*.113f,.5f,.044f+.53f*step};
        test(legSide,{sign*.09f,.90f,0},knee,.096f);
        test(legSide,knee,{sign*.126f,.09f,step},.078f);
        const V elbow={sign*.26f,1.085f-s.bend+.24f*r,s.lean-.033f+.30f*r-.19f*step};
        test(armSide,{sign*.203f,1.362f-s.bend,s.lean},elbow,.082f);
        test(armSide,elbow,{sign*(.242f-.1f*r),.81f-s.bend+.5f*r,s.lean+.08f+.5f*r-.32f*step},.073f);
    }
    h.distance*=scale;
    return h;
}
struct Wound {
    int at=0, armAt=0, armEnd=0, legEnd=0, coreEnd=0;
    Zone part=Miss;
    int8_t badArm=0,badLeg=0;
    float sidePush=0,back=0,resolve=.5f;
    float folded(int now) const { return unit((coreEnd-now)/38.f); }
    bool recent(int now) const {return part!=Miss && now>=at && now-at<30;}
    int arms(int now) const {return now<armEnd?badArm:0;}
    int legs(int now) const {return now<legEnd?badLeg:0;}
    bool active(int now) const {return recent(now)||arms(now)||legs(now)||now<coreEnd;}
    void hit(Zone zone,int now,float across,float frontal,bool turned) {
        if(zone==Miss)return;
        at=now;part=zone;
        sidePush=across;back=frontal;
        if(arm(zone)){armAt=now; badArm=int8_t(side(zone)); armEnd=now+(turned?540:255);}
        if(leg(zone)){badLeg=int8_t(side(zone)); legEnd=now+(turned?750:360);}
        if(zone==Chest||zone==Belly||zone==Head)coreEnd=now+(zone==Belly?150:96);
    }
    float force(int now) const {
        if(!recent(now))return 0;
        const int n=now-at;
        return ease((n+1)/4.f)*(1.f-ease((n-3)/(leg(part)?25.f:18.f)));
    }
    float pace(int now) const {
        float p=1;
        if(legs(now))p*=.36f+.64f*ease(1.f-(legEnd-now)/54.f);
        if(now<coreEnd)p*=.64f+.36f*ease(1.f-(coreEnd-now)/40.f);
        if(arms(now))p*=1-.13f*(1-resolve)*unit((armEnd-now)/48.f);
        if(recent(now))p*=1-.92f*force(now);
        return p;
    }
};
} }
