// Rebuild the Great Wall approach from WALL.TRG. The selector contains
// room pivots, layer IDs, clipping bounds and retained foliage triangle IDs.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <vector>

namespace trmod::homebuild::walls {
using Bytes=std::vector<unsigned char>;
using Range=std::vector<uint32_t>;
struct Geometry { Bytes vertices,indices; };
struct Vertex { int16_t p[4]; unsigned char a[12]; };
static_assert(sizeof(Vertex)==20);
using Mesh=std::vector<Vertex>;
using Box=std::array<double,6>;

inline void check(bool value) {
    if (!value) throw std::runtime_error("invalid Home wall selection");
}
struct Reader {
    const Bytes& data;
    size_t cursor=0;
    template<typename T> T take() {
        check(cursor<=data.size() && sizeof(T)<=data.size()-cursor);
        T value;
        std::memcpy(&value,&data[cursor],sizeof value);
        cursor+=sizeof value;
        return value;
    }
    unsigned next() { return take<uint32_t>(); }
};

inline int16_t roundShort(double value) {
    return static_cast<int16_t>(std::nearbyint(std::clamp(value,-32768.0,32767.0)));
}
inline void unique(Range& ids) {
    std::sort(ids.begin(),ids.end());
    ids.erase(std::unique(ids.begin(),ids.end()),ids.end());
}

// wallport.Port.thin has a fixed growth cap of 1.6 for the selected cards
// and bushes. Scale each connected plant around its own bottom centre.
inline void foliage(Reader& r,Mesh& v,Range& indices) {
    const unsigned groups=r.next();
    check(groups<=indices.size()/3);
    Range out,ids;
    for (unsigned j=0;j<groups;++j) {
        const unsigned n=r.next();
        check(n>0 && n<=(indices.size()-out.size())/3);
        ids.clear();
        for (unsigned i=0;i<n;++i) {
            size_t at=size_t(r.next())*3;
            check(at+3<=indices.size());
            ids.insert(ids.end(),indices.begin()+at,indices.begin()+at+3);
        }
        out.insert(out.end(),ids.begin(),ids.end());
        unique(ids);
        double c[3]={0,-32768,0};
        for (auto id:ids) {
            c[0]+=v[id].p[0];
            c[1]=std::max(c[1],double(v[id].p[1]));
            c[2]+=v[id].p[2];
        }
        c[0]/=ids.size();
        c[2]/=ids.size();
        for (auto id:ids) for (int k=0;k<3;++k)
            v[id].p[k]=roundShort(c[k]+(v[id].p[k]-c[k])*1.6);
    }
    indices.swap(out);
}

using Point=std::array<double,16>;
using Polygon=std::vector<Point>;
inline Polygon clip(const Polygon& points,int axis,double value,bool below) {
    Polygon out;
    for (size_t i=0;i<points.size();++i) {
        const auto& a=points[i];
        const auto& b=points[(i+1)%points.size()];
        bool ia=below ? a[axis]<=value : a[axis]>=value;
        bool ib=below ? b[axis]<=value : b[axis]>=value;
        if (ia) out.push_back(a);
        if (ia!=ib) {
            double t=(value-a[axis])/(b[axis]-a[axis]);
            Point q;
            for (int k=0;k<16;++k) q[k]=a[k]+(b[k]-a[k])*t;
            out.push_back(q);
        }
    }
    return out;
}

// Mirror wallport.box_cut. Emit untouched triangles first, then each
// clipped polygon in X-, X+, Y-, Y+, Z-, Z+ region order.
inline void cut(Mesh& v,Range& indices,const Box& box) {
    Range kept,added;
    kept.reserve(indices.size());
    for (size_t at=0;at<indices.size();at+=3) {
        bool hit=true;
        for (int k=0;k<3;++k) {
            auto a=v[indices[at]].p[k],b=v[indices[at+1]].p[k],c=v[indices[at+2]].p[k];
            if (std::max({a,b,c})<=box[k]+0.5 || std::min({a,b,c})>=box[k+3]-0.5) {
                hit=false;
                break;
            }
        }
        if (!hit) {
            kept.insert(kept.end(),indices.begin()+at,indices.begin()+at+3);
            continue;
        }
        unsigned char layer=v[indices[at]].a[3];
        Polygon inside(3);
        for (int j=0;j<3;++j) {
            const auto& p=v[indices[at+j]];
            for (int k=0;k<4;++k) inside[j][k]=p.p[k];
            for (int k=0;k<12;++k) inside[j][4+k]=p.a[k];
        }
        for (int axis=0;axis<3 && inside.size()>=3;++axis) {
            for (int side=0;side<2;++side) {
                Polygon poly=clip(inside,axis,box[axis+side*3],!side);
                if (poly.size()<3) continue;
                check(v.size()+poly.size()<=1000000 && added.size()<3000000);
                auto base=static_cast<uint32_t>(v.size());
                for (const auto& q:poly) {
                    Vertex p{};
                    for (int k=0;k<4;++k) p.p[k]=roundShort(q[k]);
                    for (int k=0;k<12;++k)
                        p.a[k]=static_cast<unsigned char>(std::clamp(std::nearbyint(q[4+k]),0.0,255.0));
                    p.a[3]=layer;
                    v.push_back(p);
                }
                for (unsigned j=1;j+1<poly.size();++j) added.insert(added.end(),{base,base+j,base+j+1});
            }
            inside=clip(inside,axis,box[axis],false);
            if (inside.size()>=3) inside=clip(inside,axis,box[axis+3],true);
        }
    }
    kept.insert(kept.end(),added.begin(),added.end());
    indices.swap(kept);
}

inline Geometry build(const Bytes& meta,const Bytes& wall) {
    Reader r{meta};
    check(r.next()==0x314c4157); // WAL1
    Reader src{wall,r.next()};
    unsigned ni=r.next(),nv=r.next(),nLayers=r.next();
    check(src.next()==ni && src.next()==nv && nLayers>0 && nLayers<=256);
    const size_t indexBase=src.cursor,vertexBase=indexBase+size_t(ni)*4;
    check(vertexBase+size_t(nv)*20<=wall.size());
    std::vector<unsigned char> layers(nLayers);
    for (auto& layer:layers) {
        unsigned n=r.take<uint16_t>();
        check(n<=255);
        layer=static_cast<unsigned char>(n);
    }
    const unsigned nBoxes=r.next();
    check(nBoxes<=8);
    std::vector<Box> boxes(nBoxes);
    for (auto& b:boxes) for (double& d:b) {
        d=r.take<double>();
        check(std::isfinite(d) && std::abs(d)<=1000000);
    }
    Geometry output;
    const unsigned records=r.next();
    check(records<=256);
    for (unsigned rec=0;rec<records;++rec) {
        double width=r.take<int32_t>(),depth=r.take<int32_t>(),dy=r.take<int32_t>();
        double x=r.take<int32_t>(),z=r.take<int32_t>();
        const unsigned start=r.next();
        std::array<unsigned,3> counts{r.next(),r.next(),r.next()};
        const unsigned thin=r.next();
        const size_t n=size_t(counts[0])+counts[1]+counts[2];
        check(thin<=1 && start+n<=ni && n && n<=3000000);
        Range ids(n);
        std::memcpy(ids.data(),&wall[indexBase+size_t(start)*4],n*4);
        Range selected=ids;
        unique(selected);
        check(selected.back()<nv && selected.size()<=1000000);
        Mesh v;
        v.reserve(selected.size());
        for (auto id:selected) {
            Vertex a;
            std::memcpy(&a,&wall[vertexBase+size_t(id)*20],20);
            a.p[0]=roundShort(width-a.p[0]);
            a.p[1]=roundShort(a.p[1]+dy);
            a.p[2]=roundShort(depth-a.p[2]);
            for (int k:{0,2}) a.a[k]=static_cast<unsigned char>(254-std::min<int>(a.a[k],254));
            check(a.a[3]<layers.size() && a.p[3]>=0);
            a.a[3]=layers[a.a[3]];
            v.push_back(a);
        }
        size_t cursor=0;
        std::array<Range,3> parts;
        for (unsigned k=0;k<3;++k) {
            check(counts[k]%3==0);
            auto& part=parts[k];
            part.reserve(counts[k]);
            for (unsigned j=0;j<counts[k];++j) {
                auto it=std::lower_bound(selected.begin(),selected.end(),ids[cursor++]);
                part.push_back(static_cast<uint32_t>(it-selected.begin()));
            }
            if (thin) foliage(r,v,part);
        }
        for (Box box:boxes) {
            for (int j:{0,3}) { box[j]-=x; box[j+2]-=z; }
            for (auto& part:parts) if (!part.empty()) cut(v,part,box);
        }
        if (parts[0].empty() && parts[1].empty() && parts[2].empty()) continue;
        auto base=static_cast<uint32_t>(output.vertices.size()/20);
        check(base+v.size()<=1000000);
        auto raw=reinterpret_cast<const unsigned char*>(v.data());
        output.vertices.insert(output.vertices.end(),raw,raw+v.size()*20);
        for (auto& part:parts) if (!part.empty()) {
            for (auto& id:part) id+=base;
            check(output.indices.size()+4*part.size()<=12000000);
            raw=reinterpret_cast<const unsigned char*>(part.data());
            output.indices.insert(output.indices.end(),raw,raw+4*part.size());
        }
    }
    check(r.cursor==meta.size());
    return output;
}
} // namespace trmod::homebuild::walls
