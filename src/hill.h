// JOY grid. File coordinates are half blocks. Queries use city units, y up.
// This view borrows its samples for exactly as long as HGHT.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace trmod {
// A slide that something stops - a boulder, a wall - is over: she gets her feet under her
// there and may walk off. One pace away the slope has her again. Once a tick, city units.
struct Brace {
    float x=0,z=0,fromX=0,fromZ=0;
    int still=0;
    bool on=false;
    bool slides(bool steep,float px,float pz) {
        if (on && std::hypot(px-x,pz-z)<=380) return false;
        on=false;
        // She may tremble to and fro in a corner: what counts is that she gets away.
        if (!steep || std::hypot(px-fromX,pz-fromZ)>90) { still=0; fromX=px; fromZ=pz; }
        else ++still;
        if (still<10) return steep;
        on=true; still=0; x=px; z=pz;
        return false;
    }
};
struct Hill {
    int u0=0, v0=0, nu=0, nv=0;
    const float* samples=nullptr;
    bool load(const void* bytes, size_t n, int blocks) {
        *this = {};
        if (!bytes) return n==0;
        if (n<32 || blocks<1 || blocks>4096) return false;
        int h[8];
        memcpy(h,bytes,32);
        const int edge=blocks*2+1;
        if (h[0]<0 || h[1]<0 || h[2]<2 || h[3]<2 || h[2]>edge || h[3]>edge ||
            h[0]>edge-h[2] || h[1]>edge-h[3] || n!=32+4*size_t(h[2])*h[3]) return false;
        const auto* p=static_cast<const float*>(bytes)+8;
        for (size_t i=0;i<(n-32)/4;++i) if (!(std::fabs(p[i])<2000000)) return false;
        u0=h[0]; v0=h[1]; nu=h[2]; nv=h[3]; samples=p;
        return true;
    }
    template<class File> bool load(const File& f) {
        size_t bytes;
        const auto* p=f.template get<uint8_t>("HILL",bytes);
        return load(p,bytes,int(f.size));
    }
    bool inside(float u,float v) const {
        return samples && u>=u0 && u<=u0+nu-1 && v>=v0 && v<=v0+nv-1;
    }
    struct Grade { float x=0, z=0; };
    float at(float x,float z,Grade* gradient=nullptr) const {
        if (!samples) return 0;
        const float u=std::clamp(x/512-u0,0.f,float(nu-1)), v=std::clamp(z/512-v0,0.f,float(nv-1));
        const int i=(std::min)(int(u),nu-2), j=(std::min)(int(v),nv-2);
        const float a=u-i, b=v-j;
        const float* p=samples+size_t(i)*nv+j;
        const float lo=p[0]*(1-a)+p[nv]*a, hi=p[1]*(1-a)+p[nv+1]*a;
        if (gradient) *gradient={((p[nv]-p[0])*(1-b)+(p[nv+1]-p[1])*b)/512,(hi-lo)/512};
        return lo*(1-b)+hi*b;
    }
    // Height on a straight ray in one quarter cell. Keep the local offset
    // in double precision: on a cliff even rounding x to a float matters.
    struct Curve { double start,linear,square; };
    Curve along(int i,int j,double x,double z,double dx,double dz) const {
        const int u=i/2-u0,v=j/2-v0;
        const auto* p=samples+size_t(u)*nv+v;
        const double a=x/512-i/2, b=z/512-j/2;
        const double east=double(p[nv])-p[0], north=double(p[1])-p[0];
        const double cross=double(p[nv+1])-p[nv]-north;
        return {p[0]+a*east+b*north+a*b*cross,
                (dx*(east+b*cross)+dz*(north+a*cross))/512,dx*dz*cross/(512*512)};
    }
    // A little hysteresis on leaving the native slide, not on entry.
    enum Footing { Run, Slide, Wall };
    static Footing footing(Grade g,bool sliding=false) {
        const float rise=std::hypot(g.x,g.z);
        return rise>1.191754f ? Wall : rise>(sliding ? .674509f : .700208f) ? Slide : Run;
    }
    static bool tilt(Grade g,bool sliding,int8_t& x,int8_t& z) {
        if (footing(g,sliding)==Run) return false;           // nobody stands on a crag's face: she goes down it
        const float scale=4/(std::max)(std::fabs(g.x),std::fabs(g.z));
        x=int8_t(std::lround(g.x*scale));
        z=int8_t(std::lround(g.z*scale));
        return true;
    }
    Grade slope(float x,float z) const {
        Grade g;
        if (inside(x/512,z/512)) at(x,z,&g);
        return g;
    }
};
}
