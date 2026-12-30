#pragma once
#include <cstddef>

namespace trmod { namespace dive {
// A regular patch at the tail of DEEP. Each sector stores the deepest
// corner for the level builder, and its own SW height for smooth queries.
constexpr unsigned rows=24, cols=20, stamp=0x52444956;
template<class Row> inline float bed(const Row* d,size_t n,float x,float z,float sand) {
    const bool patch=n>=rows*cols && d[n-1].pad==stamp;
    if (patch) n-=rows*cols;
    for (size_t i=0;i<n;++i)
        if (!d[i].dry && x>=d[i].x0 && x<=d[i].x1 && z>=d[i].z0 && z<=d[i].z1) return d[i].y;
    if (!patch) return sand;
    d+=n;
    const float u=(x-d->x0)/1024, v=(z-d->z0)/1024;
    if (u<0 || v<0 || u>=rows || v>=cols) return sand;
    const unsigned i=unsigned(u), j=unsigned(v);
    const auto h=[&](unsigned a,unsigned b) {return a<rows && b<cols ? d[a*cols+b].low : -4260.f;};
    const float f=u-i,g=v-j,a=h(i,j),b=h(i+1,j),c=h(i,j+1),e=h(i+1,j+1);
    return f>g ? a+(b-a)*f+(e-b)*g : a+(c-a)*g+(e-c)*f;
}
} }
