#pragma once
// route_manor.py: reconstruct changed triangles, then deduplicate in packed
// byte order, exactly like TrgEditor.finish. No game vertices in the plan.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <vector>

namespace trmod { namespace homebuild { namespace road {
using Bytes = std::vector<unsigned char>;
using Vertex = std::array<unsigned char,20>;
using Tri = std::array<Vertex,3>;
struct Result { Bytes indices, vertices; };
struct Row { Vertex v; unsigned ref; };
constexpr unsigned I=17260875,J=19077375,V=5160608,W=5691662;

inline void check(bool ok) {
    if (!ok) throw std::runtime_error("invalid Home road data");
}
inline unsigned read32(const unsigned char* p) {
    return unsigned(p[0]) | (unsigned(p[1])<<8) | (unsigned(p[2])<<16) | (unsigned(p[3])<<24);
}
inline int read16(const unsigned char* p) {
    return short(p[0] | (p[1]<<8));
}
inline void set(Vertex& v,int axis,int x) {
    check(x>=-32768 && x<=32767);
    v[axis*2]=(unsigned char)x;
    v[axis*2+1]=(unsigned char)(unsigned(x)>>8);
}
inline int get(const Vertex& v,int axis) {
    return read16(v.data()+axis*2);
}
struct Plan {
    const Bytes& bytes;
    size_t pos;
    const unsigned char* take(size_t n) {
        check(n<=bytes.size()-pos);
        pos+=n;
        return bytes.data()+pos-n;
    }
    unsigned next() { return read32(take(4)); }
    int small() { return read16(take(2)); }
    int one() { return *take(1); }
};
inline void normalize(Tri& tri) {
    double a[3],b[3],n[3],len=0;
    for (int j=0;j<3;++j) {
        a[j]=get(tri[2],j)-get(tri[0],j);
        b[j]=get(tri[1],j)-get(tri[0],j);
    }
    for (int j=0;j<3;++j) {
        int k=(j+1)%3,l=(j+2)%3;
        n[j]=a[k]*b[l]-a[l]*b[k];
        len+=n[j]*n[j];
    }
    len=std::sqrt(len);
    for (int j=0;j<3;++j) {
        double value=len<1e-6 ? (j==1 ? 0 : 127) : std::nearbyint(n[j]/len*127+127);
        for (auto& p:tri) p[8+j]=(unsigned char)value;
    }
}
inline Tri clip(const Tri& tri,Plan& plan) {
    int x=plan.small(), less=plan.one(), fan=plan.one(), rev=plan.one();
    auto inside=[&](int v) {return less ? v<=x : v>=x;};
    Vertex poly[4]{};
    int n=0;
    Vertex prev=tri[2];
    for (const auto& v:tri) {
        int a=get(prev,0), b=get(v,0);
        if (inside(a)!=inside(b)) {
            double w=double(x-a)/(b-a);
            auto interpolate=[&](int p,int q) {return int(std::nearbyint(p+(q-p)*w));};
            Vertex q{};
            set(q,0,x);
            for (int j=1;j<3;++j) set(q,j,interpolate(get(prev,j),get(v,j)));
            q[15]=(unsigned char)interpolate(prev[15],v[15]);
            q[19]=(unsigned char)interpolate(prev[19],v[19]);
            poly[n++]=q;
        }
        if (inside(b)) poly[n++]=v;
        prev=v;
    }
    check(fan>=1 && fan+1<n && rev<=1);
    Tri result={poly[0],poly[fan+rev],poly[fan+1-rev]};
    for (auto& q:result) {
        q[11]=tri[0][11];
        for (int k=0;k<3;++k) {
            q[12+k]=tri[0][12+k];
            q[16+k]=tri[0][16+k];
        }
    }
    normalize(result);
    return result;
}
inline Result build(const Bytes& meta,const Bytes& priorI,const Bytes& priorV) {
    check(priorI.size()==4*I && priorV.size()==20*V);
    Plan p{meta,0};
    check(!std::memcmp(p.take(4),"RTE1",4));
    std::vector<Row> rows;
    rows.reserve(J-I+180);
    auto vertex=[&](unsigned i) {
        check(i<V);
        Vertex v;
        std::memcpy(v.data(),priorV.data()+20*i,20);
        return v;
    };
    auto triangle=[&](unsigned start) {
        check(start<=I-3);
        Tri t;
        for (int j=0;j<3;++j) t[j]=vertex(read32(priorI.data()+4*(start+j)));
        return t;
    };
    for (int i=0;i<180;++i) rows.push_back({vertex(p.next()),J-I});
    unsigned count=0;
    auto emit=[&](const Tri& t) {
        check(count<=J-I-3);
        for (const auto& v:t) rows.push_back({v,count++});
    };
    while (p.pos<meta.size()) {
        int kind=p.one();
        if (kind==0) {
            unsigned start=p.next(), n=p.next();
            check(start<I && n && n<=(I-start)/3);
            int dx=p.small(),dz=p.small();
            int dy[]={p.small(),p.small(),p.small()};
            int layer=p.small(),normal=p.small();
            check(layer>=-1 && layer<=255);
            for (unsigned i=0;i<n;++i) {
                Tri t=triangle(start+3*i);
                for (int j=0;j<3;++j) {
                    Vertex& v=t[j];
                    set(v,0,get(v,0)+dx);
                    set(v,1,get(v,1)+dy[j]);
                    set(v,2,get(v,2)+dz);
                    if (layer>=0) v[11]=(unsigned char)layer;
                }
                if (normal) normalize(t);
                emit(t);
            }
        } else if (kind==1) {
            unsigned n=p.next();
            check(n && n<=(J-I-count)/3);
            for (unsigned i=0;i<n;++i) {
                auto layer=(unsigned char)p.one();
                Tri t{};
                for (auto& v:t) {
                    std::memcpy(v.data(),p.take(6),6);
                    v[11]=layer;
                    v[12]=185; v[13]=175; v[14]=155; v[15]=(unsigned char)p.one();
                    v[16]=135; v[17]=128; v[18]=115; v[19]=(unsigned char)p.one();
                }
                normalize(t);
                emit(t);
            }
        } else if (kind==2) {
            Tri t=triangle(p.next());
            emit(clip(t,p));
        } else check(false);
    }
    check(count==J-I);
    std::sort(rows.begin(),rows.end(),[](const Row& a,const Row& b) {
        return std::memcmp(a.v.data(),b.v.data(),20)<0;
    });
    Result result;
    result.indices.resize(count*4);
    result.vertices.reserve((W-V)*20);
    unsigned index=V;
    for (const auto& row:rows) {
        if (index==V || std::memcmp(result.vertices.data()+result.vertices.size()-20,row.v.data(),20)) {
            check(index<W);
            result.vertices.insert(result.vertices.end(),row.v.begin(),row.v.end());
            ++index;
        }
        if (row.ref<count) {
            unsigned value=index-1;
            std::memcpy(result.indices.data()+4*row.ref,&value,4);
        }
    }
    check(index==W);
    return result;
}
}}}
