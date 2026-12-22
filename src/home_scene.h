#pragma once
// The compiler records triangle runs, pivot and instance transforms. Vertex
// data, normals, UVs, shading and connectivity come from installed levels.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <numeric>
#include <stdexcept>
#include <vector>

namespace trmod::homebuild::scene {
using Bytes = std::vector<unsigned char>;
using Vertex = std::array<unsigned char,20>;
using List = std::vector<unsigned>;
inline void require(bool ok) {
    if (!ok) throw std::runtime_error("invalid scenery recipe or geometry");
}
template<class T> T read(const Bytes& data, size_t at) {
    require(at<=data.size() && sizeof(T)<=data.size()-at);
    T v;
    memcpy(&v,data.data()+at,sizeof(v));
    return v;
}
struct Reader {
    const Bytes& data;
    size_t pos=0;
    template<class T> T get() {
        T v=read<T>(data,pos);
        pos+=sizeof(T);
        return v;
    }
    unsigned next() {return get<unsigned>();}
    double real() {
        double d=get<double>();
        require(std::isfinite(d) && std::abs(d)<1e8);
        return d;
    }
    List runs(unsigned limit) {
        List result;
        for (unsigned i=next();i;--i) {
            unsigned start=next(), n=next();
            require(start<limit && n && n<=(limit-start)/3 && result.size()+3*n<=6000000);
            for (unsigned k=0;k<3*n;++k) result.push_back(start+k);
        }
        return result;
    }
};
struct Result { Bytes indices, vertices; };
inline int rounded(double x,int lo=-32767,int hi=32767) {
    return int(std::nearbyint(std::clamp(x,double(lo),double(hi))));
}
inline int coord(const Vertex& v,int k) {return short(v[k]+256*v[k+1]);}
inline void set(Vertex& v,int k,int value) {
    v[k]=static_cast<unsigned char>(value);
    v[k+1]=static_cast<unsigned char>(unsigned(value)>>8);
}
inline void light(std::vector<Vertex>& vs,unsigned start,bool enabled,float brightness) {
    const bool c=start==16;
    const float tint[3]={c?1.02f:1.f,c?1.f:0.99f,c?0.9f:0.95f};
    unsigned long long sum=0;
    for (auto& v:vs) sum+=v[start]+v[start+1]+v[start+2];
    double mean=float(sum)/float(3*vs.size());
    double target=c?82:76;
    double gain=std::min(2.5,0.55*target/std::max(mean,8.));
    float floor=float(std::max(0.,target-mean*gain));
    bool correct=enabled && mean<(c?58:50);
    for (auto& v:vs) for (int k=0;k<3;++k) {
        auto& a=v[start+k];
        if (correct) a=static_cast<unsigned char>(rounded((a*float(gain)+floor)*tint[k],0,240));
        a=static_cast<unsigned char>(std::clamp(a*brightness,0.f,255.f));
    }
}
inline Result build(const Bytes& meta,const std::vector<Bytes>& sources,size_t maxI,size_t maxV) {
    Reader r{meta};
    Result out;
    unsigned base=r.next(), count=r.next();
    require(count>0 && count<=100000 && base<100000000);
    std::vector<List> parts(count);
    size_t total=0;
    for (auto& part:parts) {
        unsigned sid=r.next();
        if (!sid) {
            unsigned n=r.next(), m=r.next();
            require(n && n<=(maxV-out.vertices.size())/20 && m<=(maxI-total)/4);
            for (size_t k=0;k<20ull*n;++k) out.vertices.push_back(r.get<unsigned char>());
            for (unsigned k=0;k<m;++k) {
                unsigned i=r.next();
                require(i>=base && i-base<n);
                part.push_back(i);
            }
            base+=n;
            total+=m*4ull;
            continue;
        }
        require(sid<=sources.size());
        auto& src=sources[sid-1];
        size_t at=r.next();
        unsigned flags=r.next(), ni=read<unsigned>(src,at), nv=read<unsigned>(src,at+4);
        size_t vp=at+8+4ull*ni;
        require(vp+20ull*nv<=src.size() && flags<8);
        float ax=float(r.real()), ay=float(r.real()), az=float(r.real());
        float ca=float(r.real()), sa=float(r.real());
        int dx=r.get<int>(), dy=r.get<int>(), dz=r.get<int>();
        double ox=r.real(), y=r.real(), oz=r.real(), c=r.real(), s=r.real(), scale=r.real();
        float brightness=float(r.real());
        std::array<unsigned,256> layers{};
        for (unsigned k=r.next();k;--k) {
            unsigned old=r.get<unsigned char>();
            layers[old]=r.get<unsigned short>();
            require(layers[old]<=2047);
        }
        List tri=r.runs(ni), filter=r.runs(unsigned(tri.size()));
        require(!tri.empty());
        for (unsigned& i:tri) i=read<unsigned>(src,at+8+4ull*i);
        List vi=tri;
        std::sort(vi.begin(),vi.end());
        vi.erase(std::unique(vi.begin(),vi.end()),vi.end());
        require(vi.back()<nv);
        std::vector<Vertex> vs;
        vs.reserve(vi.size());
        for (unsigned i:vi) {
            Vertex v=read<Vertex>(src,vp+20ull*i);
            float u=coord(v,0)-ax, w=coord(v,4)-az;
            double x=rounded(double(rounded(u*ca-w*sa))+dx)*scale;
            double h=rounded(double(rounded(coord(v,2)-ay))+dy)*scale;
            double z=rounded(double(rounded(u*sa+w*ca))+dz)*scale;
            set(v,0,rounded(x*c+z*s+ox));
            set(v,2,rounded(h+y));
            set(v,4,rounded(-x*s+z*c+oz));
            u=v[8]-127.f; w=v[10]-127.f;
            int nx=rounded(u*ca-w*sa+127.f,0,254)-127;
            int nz=rounded(u*sa+w*ca+127.f,0,254)-127;
            v[8]=static_cast<unsigned char>(rounded(nx*c+nz*s+127,0,254));
            v[10]=static_cast<unsigned char>(rounded(-nx*s+nz*c+127,0,254));
            if (flags&4) for (int k=8;k<=10;++k) v[k]=static_cast<unsigned char>(254-std::min(254,int(v[k])));
            unsigned layer=layers[v[11]];
            int weight=(flags&2)?0:coord(v,6);
            require(weight>=0);
            if (layer>255) weight=-1-int(((layer>>8)<<12) | std::min(4095,(weight+4)/8));
            set(v,6,weight);
            v[11]=static_cast<unsigned char>(layer);
            vs.push_back(v);
        }
        light(vs,12,flags&1,brightness);
        light(vs,16,flags&1,brightness);
        List order(vi.size()), remap(vi.size());
        std::iota(order.begin(),order.end(),0u);
        std::sort(order.begin(),order.end(),[&](unsigned a,unsigned b){return vs[a]<vs[b];});
        const Vertex* last=nullptr;
        for (unsigned i:order) {
            if (!last || *last!=vs[i]) {
                require(out.vertices.size()+20<=maxV);
                out.vertices.insert(out.vertices.end(),vs[i].begin(),vs[i].end());
                ++base;
                last=&vs[i];
            }
            remap[i]=base-1;
        }
        size_t n=filter.empty()?tri.size():filter.size();
        require(n<=(maxI-total)/4);
        total+=4*n;
        for (size_t k=0;k<n;++k) {
            unsigned id=tri[filter.empty()?k:filter[k]];
            part.push_back(remap[std::lower_bound(vi.begin(),vi.end(),id)-vi.begin()]);
        }
        if (flags&4) for (size_t k=0;k<n;k+=3) std::swap(part[k+1],part[k+2]);
    }
    for (unsigned k=0;k<count;++k) {
        unsigned id=r.next();
        require(id<count && !parts[id].empty());
        auto& p=parts[id];
        auto bytes=reinterpret_cast<const unsigned char*>(p.data());
        out.indices.insert(out.indices.end(),bytes,bytes+p.size()*4);
        p.clear();
    }
    require(r.pos==meta.size());
    return out;
}
} // namespace trmod::homebuild::scene
