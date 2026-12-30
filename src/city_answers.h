// BANG. City units, listener at head height.
#pragma once
#include "city_physics.h"
#include <algorithm>
#include <chrono>
#include <cmath>

namespace trmod { namespace citymix {
struct Field {
    enum Place { Street, Square, Beach, Tunnel, Inside, Open } place=Street;
    float ear[3]={}, right[2]={1,0}, decay=0;
    bool walls=true;
};
struct Answer {
    float metres, path, pan, gain;
};
struct Walls {
    static constexpr float M=cityphys::kUnits;
    static constexpr unsigned mask=(1u<<cityphys::BUILDING)|(1u<<cityphys::WALL);
    Field field;
    float p[3]={};
    struct Face { float x=0,z=0,d=0; };
    Face face[8];
    Answer echo[6];
    int count=0, next=0, nearRays=0;
    bool shut=false, closed=false;
    float range=0, side=0;
    float distance(float x,float y,float z) const {
        return std::hypot(x-field.ear[0],y-field.ear[1],z-field.ear[2])/M;
    }
    float pan(float x,float z) const {
        x-=field.ear[0]; z-=field.ear[2];
        return std::clamp((x*field.right[0]+z*field.right[1])/std::max(M,std::hypot(x,z)),-1.f,1.f);
    }
    void add(Face f,float via=0,float gain=1) {
        if (count>=(field.place==Field::Beach?1:field.place==Field::Square?3:6) || f.d<.35f) return;
        float path=via+f.d+distance(f.x,p[1],f.z);
        float scale=field.place==Field::Beach?.16f:field.place==Field::Square?.52f:1.f;
        echo[count++]={f.d,path,pan(f.x,f.z),scale*gain*.52f/(1+path/26)};
    }
    void trace(int k,float from,float to) {
        const float a=k*.78539816f,x=M*std::cos(a),z=M*std::sin(a);
        const float start[]={p[0]+from*x,p[1],p[2]+from*z};
        const float end[]={p[0]+to*x,p[1],p[2]+to*z};
        auto h=cityphys::ray(start,end,mask);
        if (h.hit) face[k]={h.at[0],h.at[2],from+(to-from)*h.t};
    }
    using Clock=std::chrono::steady_clock;
    void begin(const Field& f,const float* at,bool hers,Clock::time_point limit=Clock::time_point::max()) {
        *this=Walls{};
        field=f;
        std::copy_n(at,3,p);
        range=distance(p[0],p[1],p[2]);
        side=pan(p[0],p[2]);
        closed=f.place==Field::Inside || f.place==Field::Tunnel;
        if (!f.walls) { next=8; return; }
        if (!hers && range>3) shut=cityphys::ray(p,f.ear,mask).hit;
        if (range>33 || shut) { next=8; return; }
        for (;nearRays<8 && Clock::now()<limit;++nearRays) trace(nearRays,0,13);
        int pair=-1;
        for (int k=0;k<4;++k) if (face[k].d && face[k+4].d &&
            (pair<0 || face[k].d+face[k+4].d<face[pair].d+face[pair+4].d)) pair=k;
        if (f.place==Field::Street && pair<0) {
            int near=0;
            for (auto v:face) near+=v.d>0;
            if (near<2 && nearRays==8) field.place=Field::Square;
        }
        int start=0;
        if (pair>=0 && field.place!=Field::Beach) {
            closed=true;
            Face a=face[pair],b=face[pair+4];
            if (a.d>b.d) std::swap(a,b);
            add(a); add(b);
            float span=a.d+b.d;
            add(b,2*a.d,.63f);
            add(a,2*span,.41f);
            start=pair+1;
        }
        for (int j=0;j<8;++j) {
            int k=(j+start)%8;
            if (k%4!=pair && face[k].d) add(face[k]);
        }
    }
    // Continue the same rays on later ticks. The delay still runs from the muzzle.
    bool more() const {
        return next<8 && count<(field.place==Field::Beach?1:field.place==Field::Square?3:6);
    }
    void further() {
        int k=next++;
        if (face[k].d) return;
        trace(k,k<nearRays?13.f:0.f,140);
        add(face[k]);
    }
};
} }
