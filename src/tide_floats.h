// JOY tide. The seven moorings in beach_plan. All their drawings,
// grips, decks and collision pieces move by the same vertical distance.
#pragma once
#include "tide_bay.h"

namespace trmod::tide {
struct Mooring { float u,v,keel; };
constexpr Mooring moorings[]={{369,44,.437f},{355,40.2f,.176f},{362,40.2f,.176f},
    {370,40.2f,.407f},{371,47.5f,.176f},{363,47.5f,.176f},{356,47.5f,.176f}};
constexpr float built=-2560+.065f*434;
inline std::atomic<float> rest[7]{};
template<class Grid> void sound(const Grid& grid) {
    for (int i=0;i<7;++i) {
        const Mooring m=moorings[i];
        const float x=m.u*1024,z=m.v*1024;
        float y=grid.at(x,z);
        if (!i) for (float dx:{-810.f,0.f,810.f}) for (float dz:{-573.f,573.f})
            y=(std::max)(y,grid.at(x+dx,z+dz));
        rest[i]=y+434*m.keel-built;
    }
}
inline int mooring(float x,float y,float z) {
    if (x<354*1024 || x>372*1024 || fabsf(y-built)>2) return -1;
    for (int i=0;i<7;++i)
        if (fabsf(x-moorings[i].u*1024)<2 && fabsf(z-moorings[i].v*1024)<2) return i;
    return -1;
}
inline float rise(int i) {
    const auto m=moorings[i];
    return (std::max)(rest[i].load(),water(m.u,m.v)+.065f*434-built);
}
inline bool raft(float x,float z) { return fabsf(x-369*1024)<1460 && fabsf(z-44*1024)<810; }
template<class Slab> bool deck(const Slab& s) {
    return s.surface==1 && raft(s.a[0],s.a[2]) && raft(s.b[0],s.b[2]) &&
        s.a[1]>built+230 && s.a[1]<built+420;
}
}
