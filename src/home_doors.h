// Home door and hall geometry. The plan names the source endpoints for
// each cut, local translations and the cells replacing the tutorial crates.
#pragma once
#include "home_scene.h"
#include <cstdint>
#include <map>
#include <set>

namespace trmod::homebuild::doors {
using scene::Bytes;
using scene::Vertex;
using scene::Reader;
using scene::coord;
using scene::set;
using scene::require;
using scene::read;
using RGB = std::array<double,6>;
constexpr int channels[] = {12,13,14,16,17,18};

inline Vertex vertex(const Bytes& out, unsigned id) {
    return read<Vertex>(out,20ull*id);
}

// Solve the discrete Laplace equation on the hall floor. The original edge
// colours are fixed. Adjacent triangles meet at their welded XZ positions.
inline void relight(Reader& plan, Bytes& out) {
    auto count=plan.next(), split=plan.next();
    require(count && count<=8192 && count%3==0 && split<count);
    const int x0=plan.get<int>(), x1=plan.get<int>(), z0=plan.get<int>(), z1=plan.get<int>();
    std::map<std::pair<int,int>,unsigned> lookup;
    std::vector<Vertex> points;
    std::vector<unsigned> which, total;
    std::vector<RGB> value;
    for (unsigned i=0; i<count; ++i) {
        auto v=vertex(out,plan.next());
        auto key=std::make_pair(coord(v,0),coord(v,4));
        auto slot=lookup.emplace(key,static_cast<unsigned>(lookup.size()));
        if (slot.second) {
            total.push_back(0);
            value.push_back({});
        }
        auto id=slot.first->second;
        points.push_back(v);
        which.push_back(id);
        if (i>=split) {
            ++total[id];
            for (int c=0; c<6; ++c) value[id][c]+=v[channels[c]];
        }
    }
    std::vector<unsigned> freeIds;
    RGB mean{};
    unsigned fixed=0;
    for (const auto& entry:lookup) {
        int x=entry.first.first, z=entry.first.second;
        auto i=entry.second;
        if (total[i]) for (double& v:value[i]) v/=total[i];
        if (total[i] && (x<=x0 || x>=x1 || z<=z0 || z>=z1)) {
            for (int c=0; c<6; ++c) mean[c]+=value[i][c];
            ++fixed;
        } else freeIds.push_back(i);
    }
    require(fixed>0);
    for (double& v:mean) v/=fixed;
    for (auto i:freeIds) if (!total[i]) value[i]=mean;
    std::vector<std::set<unsigned>> edges(value.size());
    for (unsigned j=0; j<count; j+=3) {
        for (int k=0; k<3; ++k) {
            unsigned a=which[j+k], b=which[j+(k+1)%3];
            edges[a].insert(b);
            edges[b].insert(a);
        }
    }
    auto next=value;
    for (int step=0; step<3000; ++step) {
        for (unsigned i:freeIds) {
            RGB sum{};
            for (unsigned j:edges[i])
                for (int c=0; c<6; ++c) sum[c]+=value[j][c];
            for (int c=0; c<6; ++c) next[i][c]=sum[c]/static_cast<double>(edges[i].size());
        }
        next.swap(value);
    }
    for (unsigned i=0; i<count; ++i) {
        auto& p=points[i];
        for (int c=0; c<6; ++c)
            p[channels[c]]=static_cast<unsigned char>(std::nearbyint(value[which[i]][c]));
        out.insert(out.end(),p.begin(),p.end());
    }
}

inline Bytes build(const Bytes& meta, const Bytes& gym, const Bytes& assault) {
    Reader plan{meta};
    require(plan.next()==0x31524f44u); // DOR1
    Bytes out;
    RGB sun{};
    bool hasLight=false, hasFloor=false;
    while (plan.pos<meta.size()) {
        require(out.size()<2000000);
        Vertex v{};
        auto op=plan.get<uint8_t>();
        if (op==1 || op==2) {
            v=read<Vertex>(op==1 ? gym : assault,plan.next());
        } else if (op==3) {
            v=vertex(out,plan.next());
            for (int k=0; k<6; k+=2) set(v,k,coord(v,k)+plan.get<int16_t>());
        } else if (op==4) {
            auto a=vertex(out,plan.next());
            auto b=vertex(out,plan.next());
            double t=plan.real();
            require(t>=0 && t<=1);
            // Coordinates are the rounded world-plane intersection, while
            // attributes interpolate between the two prior cut endpoints.
            for (int k=0; k<6; k+=2) set(v,k,plan.get<int16_t>());
            auto blend=[&](int x,int y) {return static_cast<int>(std::nearbyint(x*(1.-t)+y*t));};
            set(v,6,blend(coord(a,6),coord(b,6)));
            for (int j=8; j<20; ++j) v[j]=static_cast<unsigned char>(blend(a[j],b[j]));
            v[11]=a[11];
        } else if (op==5) {
            auto src=vertex(out,plan.next());
            int sign=plan.get<int8_t>();
            require(sign==1 || sign==-1);
            v=src;
            set(v,0,plan.get<int16_t>()+sign*coord(src,4));
            set(v,4,plan.get<int16_t>()-sign*coord(src,0));
            v[8]=static_cast<unsigned char>(127+sign*(src[10]-127));
            v[10]=static_cast<unsigned char>(127-sign*(src[8]-127));
        } else if (op==6) {
            require(!hasFloor);
            relight(plan,out);
            hasFloor=true;
            continue;
        } else if (op==7) {
            unsigned count=plan.next();
            require(count<=65536);
            sun={};
            for (unsigned i=0; i<count; ++i) {
                auto sample=vertex(out,plan.next());
                for (int c=0; c<6; ++c) sun[c]+=sample[channels[c]];
            }
            for (double& channel:sun) channel=count ? channel/count : 6.;
            hasLight=true;
            continue;
        } else if (op==8) {
            require(hasLight);
            for (int k=0; k<6; k+=2) set(v,k,plan.get<int16_t>());
            for (int k=8; k<=10; ++k) v[k]=plan.get<uint8_t>();
            auto corner=plan.get<uint8_t>();
            require(corner<4);
            for (int c=0; c<6; ++c) v[channels[c]]=static_cast<unsigned char>(sun[c]);
            v[15]=(corner==1 || corner==2) ? 255 : 0;
            v[19]=corner>=2 ? 255 : 0;
        } else {
            throw std::runtime_error("Home: invalid doorway operation");
        }
        out.insert(out.end(),v.begin(),v.end());
    }
    return out;
}
} // trmod::homebuild::doors
