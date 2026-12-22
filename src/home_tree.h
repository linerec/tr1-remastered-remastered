// ASSAULT room 98. Rebuild the trunk and foliage prototype directly from
// the player's TRG. A hedge uses the same vertex layout as a full tree.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <unordered_map>
#include <vector>

namespace trmod::homebuild::trees {
using Bytes = std::vector<unsigned char>;
constexpr unsigned trunk=705, vertexCount=3405, trunkTriangles=894, indexCount=13050;
struct Grove { Bytes vertices,indices; };
// The tree at its place in ASSAULT room 98, trunk first, on Home's layers. next is where the poses start.
struct Prototype {
    Bytes vertices;
    std::array<unsigned,indexCount> indices{};
    size_t next=0;
    unsigned count=0;
};

inline void check(bool ok) {
    if (!ok) throw std::runtime_error("invalid Home tree geometry");
}
template<class T>
inline T get(const Bytes& data,size_t offset) {
    check(offset<=data.size() && sizeof(T)<=data.size()-offset);
    T v;
    std::memcpy(&v,data.data()+offset,sizeof v);
    return v;
}
// Match numpy.rint even if the host sets a non-default integer rounding mode.
inline int rounded(double x) {
    check(x>=-32768.0 && x<=32767.0);
    int lo=static_cast<int>(std::floor(x));
    const double d=x-lo;
    return lo+(d>0.5 || (d==0.5 && (lo&1)));
}
inline void position(unsigned char* dest,double x) {
    int16_t n=static_cast<int16_t>(rounded(x));
    std::memcpy(dest,&n,sizeof n);
}
inline unsigned char normal(double n) {
    return static_cast<unsigned char>(std::clamp(rounded(n+127),0,254));
}

inline Prototype prototype(const Bytes& meta,const Bytes& assault) {
    Prototype tree;
    size_t& cursor=tree.next;
    auto next=[&] {
        auto n=get<uint32_t>(meta,cursor);
        cursor+=4;
        return n;
    };
    check(next()==0x31455254); // TRE1
    const size_t blob=next();
    const unsigned ni=next(),nv=next(),count=next();
    check(get<uint32_t>(assault,blob)==ni && get<uint32_t>(assault,blob+4)==nv);
    const size_t indices=blob+8,vertices=indices+size_t(ni)*4;
    check(vertices+size_t(nv)*20<=assault.size() && count<=2048);
    Bytes& base=tree.vertices;
    base.resize(vertexCount*20);
    auto& pattern=tree.indices;
    unsigned v=0,i=0;
    for (unsigned part=0;part<2;++part) {
        const unsigned n=part ? vertexCount-trunk : trunk;
        const unsigned triangles=part ? indexCount/3-trunkTriangles : trunkTriangles;
        std::unordered_map<unsigned,unsigned> local;
        for (unsigned j=0;j<n;++j,++v) {
            unsigned id=next();
            check(id<nv && local.emplace(id,v).second);
            auto* p=&base[20*v];
            std::memcpy(p,&assault[vertices+size_t(id)*20],20);
            check(p[11]==21+part);
            p[11]=static_cast<unsigned char>(60+part);
        }
        for (unsigned j=0;j<triangles;++j) {
            const size_t off=next();
            check(off>=indices && off+12<=vertices && (off-indices)%12==0);
            for (int k=0;k<3;++k) {
                auto it=local.find(get<uint32_t>(assault,off+k*4));
                check(it!=local.end());
                pattern[i++]=it->second;
            }
        }
    }
    check(i==indexCount && v==vertexCount && cursor+96*count==meta.size());
    tree.count=count;
    return tree;
}

inline Grove build(const Bytes& meta,const Bytes& assault) {
    const Prototype tree=prototype(meta,assault);
    const Bytes& base=tree.vertices;
    const auto& pattern=tree.indices;
    const unsigned count=tree.count;
    size_t cursor=tree.next;
    Grove result{Bytes(count*vertexCount*20),Bytes(count*indexCount*4)};
    for (unsigned t=0;t<count;++t) {
        std::array<double,12> pose;
        for (double& p:pose) {
            p=get<double>(meta,cursor);
            cursor+=8;
            check(std::isfinite(p) && std::abs(p)<=1e7);
        }
        auto [ox,oz,x,y,z,scale,ca,sa,height,r,g,b]=pose;
        const double tint[]={r,g,b};
        size_t start=vertexCount*t*20;
        std::memcpy(&result.vertices[start],base.data(),base.size());
        for (unsigned j=0;j<vertexCount;++j) {
            const unsigned offset=j*20;
            auto* p=&result.vertices[start+offset];
            double px=get<int16_t>(base,offset)-5632;
            double py=get<int16_t>(base,offset+2)-2304;
            double pz=get<int16_t>(base,offset+4)-1536;
            position(p,(px*ca-pz*sa)*scale+x-ox);
            int h=rounded(py*scale+y);
            position(p+4,(px*sa+pz*ca)*scale+z-oz);
            double nx=p[8]-127,nz=p[10]-127;
            p[8]=normal(nx*ca-nz*sa);
            p[10]=normal(nx*sa+nz*ca);
            if (height!=0 && j>=trunk) {
                h=rounded(2560+(h-2560+875*scale)*height);
                for (int attr:{12,16}) for (int k=0;k<3;++k) {
                    auto& c=p[attr+k];
                    c=static_cast<unsigned char>(std::clamp(c*tint[k],0.0,255.0));
                }
            }
            position(p+2,h);
        }
        for (unsigned j=0;j<indexCount;++j) {
            uint32_t id=t*vertexCount+pattern[j];
            std::memcpy(&result.indices[4*(t*indexCount+j)],&id,4);
        }
    }
    return result;
}
} // namespace trmod::homebuild::trees
