// Half-angle in degrees. Sample a disc normal to the actual shot, including when aiming straight down.
#pragma once
#include "city_fight.h"
#include <cmath>
namespace trmod { namespace fight {
struct Round { float still, run, kick, damage, sure, spent; };
constexpr Round rounds[] = {
    {}, {.46f,1.85f,.23f,48,25,58}, {.29f,1.34f,.48f,106,40,76}, {.76f,2.20f,.21f,32,15,42},
    {3.2f,5.20f,1.1f,36,5,25}, {.22f,1.32f,.17f,62,45,85}, {.62f,1.92f,.3f,30,18,46}
};
inline float opening(Gun gun,float pace,float heat) {
    const auto& r=rounds[gun];
    return r.still+(r.run-r.still)*pace+heat;
}
inline float damage(Gun gun,float metres) {
    const auto& r=rounds[gun];
    const float a=(metres-r.sure)/(r.spent-r.sure);
    return r.damage*(1-(a<0?0:a>1?1:a)*(gun==Shotgun?.90f:.65f));
}
inline void scatter(float d[3],float degrees,float u,float v) {
    const float r=std::tan(degrees*.017453293f)*std::sqrt(u), a=v*6.2831853f;
    const float x=r*std::cos(a), y=r*std::sin(a), m=1/std::sqrt(1+r*r);
    const float h=std::sqrt(d[0]*d[0]+d[2]*d[2]);
    const float c=h>1e-6f?d[2]/h:1, s=h>1e-6f?d[0]/h:0;
    d[0]=(d[0]+x*c-y*s*d[1])*m;
    d[2]=(d[2]-x*s-y*c*d[1])*m;
    d[1]=(d[1]+y*h)*m;
}
} }
