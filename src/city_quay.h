// Port-side furniture that leaves with the auction or travels with the drill.
// The renderer publishes poses. Queries never access the renderer or a calendar.
#pragma once
#include "city_walls.h"
#include <atomic>
#include <cmath>
namespace trmod { namespace quay {
inline std::atomic<bool> ready{false}, sale{false};
inline std::atomic<float> leaf{0}, carriage{-5.8f};
struct Hull {
    std::atomic<float> x{0}, y{0}, z{0}, yaw{0};
    void publish(float X,float Y,float Z,float a) {
        y.store(Y/434,std::memory_order_relaxed);
        z.store(Z,std::memory_order_relaxed);
        yaw.store(a,std::memory_order_relaxed);
        x.store(X,std::memory_order_release);
    }
};
inline Hull lifeboat, crabber;
constexpr float c=.98768834f, s=.15643447f, pi=3.14159265f;
// Narrow diagonal supports are steep enough that the upper part of the
// same member would otherwise block the shins standing on the lower part.
// Keep both side contacts when coming across the iron or swimming below.
template<class P> inline bool onBrace(const P& q,float x,float z,float low) {
    if (!(q.surface&2048)) return false;
    float dx=q.b[0]-q.a[0],dz=q.b[2]-q.a[2];
    x-=q.a[0]; z-=q.a[2];
    float t=(x*dx+z*dz)/(dx*dx+dz*dz);
    if (t<0 || t>1 || fabsf(low-(q.a[1]+t*(q.b[1]-q.a[1])))>185) return false;
    x-=t*dx; z-=t*dz;
    return x*x+z*z<82*82;
}
template<class F> inline void outlines(float x,float z,float low,float high,F add) {
    if (x<329*1024 || x>494*1024 || z<92*1024 || z>213*1024 || !ready) return;
    int id=0;
    auto box = [&](float X,float Z,float ca,float sa,float a,float b,float d,float A,float B,float D) {
        if (low>=B*434 || high<=b*434) return;
        cityphys::walls::Outline o{};
        o.index=-19340-id++; o.kind=2; o.matter=10;
        o.low=b*434; o.high=B*434; o.n=4;
        for (int i=0;i<4;++i) {
            float u=i<2?a:A, v=i==0||i==3?d:D;
            o.x[i]=X-x+434*(ca*u+sa*v);
            o.z[i]=Z-z+434*(sa*u-ca*v);
            o.cover[i]=-1e9f;
        }
        cityphys::walls::normals(o);
        add(o);
    };
    auto afloat = [&](const Hull& craft,float length,float width) {
        float X=craft.x.load(std::memory_order_acquire);
        if (X<=0 || fabsf(X-x)>15*1024) return;
        float Z=craft.z, angle=craft.yaw, y=craft.y;
        if (fabsf(Z-z)>15*1024) return;
        for (int i=-2;i<=2;++i) {
            float w=width*(i==2?.51f:i==-2?.81f:1.f);
            box(X,Z,cosf(angle),sinf(angle),(i-.5f)*length/5,y-.94f,-w,
                (i+.5f)*length/5,y+(abs(i)<2?2.33f:1.27f),w);
        }
    };
    afloat(lifeboat,9.3f,1.47f);
    afloat(crabber,10.6f,1.79f);
    if (x>368*1024 || z<114*1024 || z>165*1024) return;
    if (z<131*1024) {
        const float X=345.195f*1024,Z=124.65f*1024;
        for (int sign : {-1,1}) {
            float a=-pi*.05f-sign*(1.f-leaf)*pi*.5f;
            box(X+434*(c*.21f+s*sign*2.79f),Z+434*(-s*.21f+c*sign*2.79f),
                cosf(a),sinf(a),0,.12f,-.11f,2.76f,4.46f,.11f);
        }
        float at=carriage;
        for (int i=-2;i<=2;++i) {
            float d=at+i*1.86f, w=i==2?.72f:1.47f, y=d>0?-.1853f*d:0;
            box(X,Z,c,-s,d-.93f,y+.14f,-w,d+.93f,y+(lifeboat.x>0?.78f:abs(i)<2?4.07f:2.62f),w);
        }
    } else if (sale) {
        for (int i=0;i<5;++i) {
            float u=-21.f+6*i;
            box(340.6f*1024,150*1024,s,c,u-1.16f,0,10.57f,u+1.16f,.52f,11.59f);
        }
        box(340.6f*1024,150*1024,s,c,-18.42f,0,10.25f,-17.58f,2.08f,11.11f);
    }
}
} }
