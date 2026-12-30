// JOY keep. Follow the same wrist and first knuckle as city_body.
#pragma once
#include "city_people_pose.h"
#include "toys.h"

namespace trmod { namespace keep {
inline bool palms(const city::Person& who,double clock,toys::P& left,toys::P& right) {
    city::Take k;
    float duration;
    if(!city::sample(who,clock,nullptr,0,k,duration)) return false;
    using toys::P;
    auto hand=[&](int joint) {
        auto along=k.off[joint+1];
        float d=39/(k.scale*sqrtf(along.x*along.x+along.y*along.y+along.z*along.z+1e-10f));
        P p{along.x*d,along.y*d,along.z*d};
        for(int j=joint;j>=0;j=(j==6 || j==14)?3:j-1) {
            auto q=k.turn[j],a=j?k.off[j]:k.hips;
            P r{2*(q.y*p.z-q.z*p.y),2*(q.z*p.x-q.x*p.z),2*(q.x*p.y-q.y*p.x)};
            p={a.x+p.x+q.w*r.x+q.y*r.z-q.z*r.y,a.y+p.y+q.w*r.y+q.z*r.x-q.x*r.z,
               a.z+p.z+q.w*r.z+q.x*r.y-q.y*r.x};
        }
        const auto& b=who.now;
        float c=cosf(b.yaw),s=sinf(b.yaw);
        return P{b.p[0]+k.scale*(s*p.z-c*p.x),b.p[1]+k.scale*(p.y+k.lift),b.p[2]+k.scale*(s*p.x+c*p.z)};
    };
    left=hand(9); right=hand(17);
    return true;
}
} }
