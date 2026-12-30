// Top faces from the near meshes. Keep the triangle, including its pitch:
// neither a sampled height field nor a broad boot test can resolve two nosings.
#pragma once
#include "city_walls.h"

namespace trmod { namespace cityphys { namespace steps {
enum Layer : uint32_t { Street = 1, Tread, Roof, Fitting };
struct Face {
    float p[9];
    uint32_t layer;
    bool inside(float x,float z) const {
        const float a = x-p[0], b = z-p[2], u = p[3]-p[0], v = p[5]-p[2], r = p[6]-p[0], s = p[8]-p[2];
        const float det = u*s-v*r, i = a*s-b*r, j = b*u-a*v;
        return det > 0 ? i >= 0 && j >= 0 && i+j <= det : i <= 0 && j <= 0 && i+j >= det;
    }
};
struct Solid {
    float xz[16], low, high;
    uint32_t count, layer;
};
struct Cut { uint32_t index; float high; };
static_assert(sizeof(Face)==40 && sizeof(Solid)==80 && sizeof(Cut)==8,"fit_climb");
struct Plane { float dx, dz; };
struct Grid {
    const Face* faces = nullptr;
    std::vector<Plane> gradient;
    std::vector<uint32_t> first, item;
    int side = 0;
    int cell(float x) const { return (std::min)(side-1,(std::max)(0,int(x/walls::kCell))); }
    void load(const Face* rows,size_t count,int blocks) {
        if (!count) return;
        faces = rows;
        side = (blocks+3)/4;
        first.assign(size_t(side)*side+1,0);
        gradient.resize(count);
        for (int pass=0;pass<2;++pass) {
            for (size_t n=0;n<count;++n) {
                const float* p = rows[n].p;
                const float u=p[3]-p[0], v=p[5]-p[2], r=p[6]-p[0], s=p[8]-p[2], det=u*s-v*r;
                if (fabsf(det)<1) continue;
                const int i0=cell((std::min)({p[0],p[3],p[6]})), i1=cell((std::max)({p[0],p[3],p[6]}));
                const int j0=cell((std::min)({p[2],p[5],p[8]})), j1=cell((std::max)({p[2],p[5],p[8]}));
                if ((i1-i0+1)*(j1-j0+1)>1024) continue;
                if (!pass) gradient[n] = {((p[4]-p[1])*s-(p[7]-p[1])*v)/det,((p[7]-p[1])*u-(p[4]-p[1])*r)/det};
                for (int i=i0;i<=i1;++i) for (int j=j0;j<=j1;++j) {
                    auto& at = first[size_t(i)*side+j];
                    if (pass) item[--at]=uint32_t(n);
                    else ++at;
                }
            }
            if (pass) break;
            for (size_t i=1;i<first.size();++i) first[i]+=first[i-1];
            item.resize(first.back());
        }
    }
    float height(size_t n,float x,float z) const {
        const float* p=faces[n].p;
        return p[1]+(x-p[0])*gradient[n].dx+(z-p[2])*gradient[n].dz;
    }
    float floor(float x,float z,float low,float high) const {
        if (!side) return -1e9f;
        const size_t c=size_t(cell(x))*side+cell(z);
        float top=-1e9f;
        for (uint32_t k=first[c];k<first[c+1];++k) {
            const auto n=item[k];
            const float y=height(n,x,z);
            if (y>=low && y<=high && y>top && faces[n].inside(x,z)) top=y;
        }
        return top;
    }
    bool ray(size_t c,const float* a,const float* d,float lo,float hi,float& best,float* normal) const {
        if (!side) return false;
        bool hit=false;
        for (uint32_t k=first[c];k<first[c+1];++k) {
            const auto n=item[k];
            const Plane g=gradient[n];
            const float rate=d[1]-g.dx*d[0]-g.dz*d[2];
            if (rate>=-1e-5f) continue;
            const float t=(height(n,a[0],a[2])-a[1])/rate;
            if (t<=0 || t<lo || t>hi || t>=best || !faces[n].inside(a[0]+t*d[0],a[2]+t*d[2])) continue;
            best=t;
            normal[1]=1/sqrtf(1+g.dx*g.dx+g.dz*g.dz);
            normal[0]=-g.dx*normal[1]; normal[2]=-g.dz*normal[1];
            hit=true;
        }
        return hit;
    }
};
} } }
