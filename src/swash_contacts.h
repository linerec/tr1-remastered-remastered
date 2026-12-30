// JOY swash. Body contacts in the city's axes.
#pragma once
#include "swash.h"
#include <cmath>
namespace trmod::swash {
inline void hoof(const float m[3][4],const uint32_t* offset,float cycle) {
    // One landing per quarter stride. The same packed deformation as
    // year_gl, including the stagger of the hind feet.
    constexpr float bind[][3]={{-56.70f,.045f,148.94f},{61.50f,0,193.43f},
        {-56.34f,1.351f,-249.74f},{61.11f,.132f,-205.28f}};
    constexpr int order[]={2,0,3,1};
    float beat=(cycle-1)*(.63661977f);
    int i=order[int(beat)&3];
    if (beat-int(beat)>.1f) return;
    auto xyz=[&](int j) {
        auto& a=bind[i];
        int d=int((offset[i]>>(10*j))&1023);
        return m[j][3]+m[j][0]*a[0]+m[j][1]*a[1]+m[j][2]*a[2]+float(d>=512 ? d-1024 : d);
    };
    float x=xyz(0),z=xyz(2);
    auto w=at(x,z);
    if (w.valid && xyz(1)<w.surface+32) push(x,z,m[0][2],m[2][2],.27f);
}
inline void bow(float x,float z,float u,float v,float yaw) {
    float speed=std::hypot(u,v);
    if (speed<.18f) return;
    float s=std::sin(yaw),c=std::cos(yaw);
    for (float side:{-.52f,0.f,.52f})
        push((x+2.85f*s+side*c)*metre,(z+2.85f*c-side*s)*metre,
             u+side*c,v-side*s,speed<6 ? speed*.064f : .38f);
}
}
