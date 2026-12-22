// Player-side StreetDressing.finish. Split existing street triangles, sample
// elliptical shadows, deduplicate in TRG_VDT field order, retain alpha passes.
#pragma once
#include "home_scene.h"
#include "wide_tex.h"

namespace trmod::homebuild::dressing {
using scene::Bytes;
using scene::Result;
using scene::Reader;
using scene::require;
using scene::read;
using Point = std::array<int,16>; // p[4], n[4], l[4], c[4]
using Triangle = std::array<Point,3>;

inline Point unpack(const Bytes& vertices, unsigned id) {
    auto v = read<scene::Vertex>(vertices, 20ull*id);
    Point p{};
    for (int j=0; j<3; ++j) p[j]=scene::coord(v, 2*j);
    std::copy(v.begin()+8, v.end(), p.begin()+4);
    p[7]=wide::decode(v[11], static_cast<int16_t>(scene::coord(v,6)), &p[3]);
    return p;
}

inline void pack(Bytes& out, const Point& p) {
    scene::Vertex v{};
    for (int j=0; j<3; ++j) scene::set(v,2*j,p[j]);
    for (int j=4; j<16; ++j) v[j+4]=static_cast<unsigned char>(p[j]);
    int16_t w;
    require(wide::encode(p[7],p[3],v[11],w));
    scene::set(v,6,w);
    out.insert(out.end(),v.begin(),v.end());
}

inline Point midpoint(const Point& a, const Point& b) {
    Point m;
    for (int i=0; i<16; ++i) {
        int sum=a[i]+b[i];
        m[i]=(sum-(sum<0))/2; // floor division, also for negative coordinates
    }
    return m;
}

struct Shadow { double x,z,rx,rz,strength; };

struct Ground {
    int x,z;
    bool yard;
    std::vector<Shadow> shadows;
    std::vector<Point> points;

    bool select(Triangle& tri, const std::array<int,4>& layers) const {
        const int layer=tri[0][7];
        if (std::find(layers.begin(),layers.end(),layer)==layers.end()) return false;
        int x0=32768,x1=-32768,z0=32768,z1=-32768;
        int sx=3*x, sz=3*z;
        for (const auto& p:tri) {
            if (p[1]!=2560 || p[5]!=0 || p[7]!=layer) return false;
            x0=std::min(x0,p[0]); x1=std::max(x1,p[0]);
            z0=std::min(z0,p[2]); z1=std::max(z1,p[2]);
            sx+=p[0]; sz+=p[2];
        }
        if (yard && sx>=33*3072 && sx<40*3072 && sz>=301*3072 && sz<306*3072) {
            for (auto& p:tri) {
                p[7]=layers[0];
                p[8]=102; p[9]=99; p[10]=94;
                p[12]=86; p[13]=83; p[14]=80;
            }
            return true;
        }
        for (const auto& s:shadows)
            if (x+x1>=s.x-s.rx && x+x0<=s.x+s.rx && z+z1>=s.z-s.rz && z+z0<=s.z+s.rz)
                return true;
        return false;
    }

    void emit(const Triangle& t, int depth) {
        if (depth) {
            Point a=midpoint(t[0],t[1]), b=midpoint(t[1],t[2]), c=midpoint(t[2],t[0]);
            emit({t[0],a,c},depth-1);
            emit({a,t[1],b},depth-1);
            emit({c,b,t[2]},depth-1);
            emit({a,b,c},depth-1);
            return;
        }
        for (Point p:t) {
            double ao=0.;
            for (const auto& s:shadows) {
                double dx=(x+p[0]-s.x)/s.rx, dz=(z+p[2]-s.z)/s.rz;
                double r=std::max(0.,1.-(dx*dx+dz*dz));
                ao=std::max(ao,s.strength*(r*r));
            }
            for (int j : {8,9,10,12,13,14})
                p[j]=static_cast<int>(std::nearbyint(p[j]*(1.-ao)));
            points.push_back(p);
        }
    }

    void weld(Result& out, unsigned first) const {
        scene::List order(points.size()), ids(points.size());
        std::iota(order.begin(),order.end(),0u);
        std::sort(order.begin(),order.end(),[&](unsigned a,unsigned b){return points[a]<points[b];});
        const Point* last=nullptr;
        for (unsigned j:order) {
            if (!last || *last!=points[j]) {
                pack(out.vertices, points[j]);
                ++first;
                last=&points[j];
            }
            ids[j]=first-1;
        }
        const auto* bytes=reinterpret_cast<const unsigned char*>(ids.data());
        out.indices.insert(out.indices.end(),bytes,bytes+4*ids.size());
    }
};

inline Result build(const Bytes& meta, const Bytes& priorI, const Bytes& priorV) {
    Reader r{meta};
    require(r.next()==0x31535244u); // DRS1
    const auto ni=r.next(), nv=r.next();
    require(ni*4ull==priorI.size() && nv*20ull==priorV.size() && nv<100000000);
    std::array<int,4> layers;
    for (int& layer:layers) {
        layer=r.get<int>();
        require(layer>0 && layer<=wide::MAX_LAYER);
    }
    Result out;
    auto append=[&](unsigned pos,unsigned n) {
        require(pos<=ni && n<=ni-pos && out.indices.size()+4ull*n<=64000000);
        const auto* begin=priorI.data()+4ull*pos;
        out.indices.insert(out.indices.end(),begin,begin+4ull*n);
    };
    unsigned records=r.next();
    require(records && records<=2048);
    size_t scanned=0, samples=0;
    for (unsigned j=0; j<records; ++j) {
        unsigned start=r.next(), count=r.next();
        unsigned cut=r.next(), ncut=r.next(), blend=r.next(), nblend=r.next();
        Ground g{};
        g.x=r.get<int>(); g.z=r.get<int>(); g.yard=r.next()!=0;
        unsigned ns=r.next();
        require(g.x>=-10000000 && g.x<=10000000 && g.z>=-10000000 && g.z<=10000000);
        require(ns && ns<=2048 && start<=ni && count<=ni-start && count%3==0);
        scanned+=count;
        require(scanned<=50000000);
        for (unsigned k=0; k<ns; ++k) {
            Shadow s{r.real(),r.real(),r.real(),r.real(),r.real()};
            require(s.rx>0 && s.rz>0 && s.strength>=0 && s.strength<=1);
            g.shadows.push_back(s);
        }
        unsigned run=start;
        for (unsigned pos=start; pos<start+count; pos+=3) {
            Triangle tri;
            for (int k=0; k<3; ++k) tri[k]=unpack(priorV,read<unsigned>(priorI,4ull*(pos+k)));
            if (!g.select(tri,layers)) continue;
            samples+=48;
            require(samples<=1000000);
            append(run,pos-run);
            run=pos+3;
            g.emit(tri,2);
        }
        if (g.points.empty()) continue;
        append(run,start+count-run);
        g.weld(out,nv+static_cast<unsigned>(out.vertices.size()/20));
        append(cut,ncut);
        append(blend,nblend);
    }
    require(r.pos==meta.size());
    return out;
}
} // trmod::homebuild::dressing
