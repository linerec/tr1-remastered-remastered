#pragma once
// Reassemble Home's shared vertex buffers, then replay road and ground edits.
#include "home_scene.h"
#include "home_tree.h"
#include "home_wall.h"
#include "home_doors.h"
#include "home_road.h"
#include "home_dressing.h"

namespace trmod::homebuild::estate {
using scene::Bytes;
using scene::read;
using scene::require;
using scene::Result;
struct Bank {
    const Bytes *indices, *vertices;
    size_t io, vo;
    unsigned ni, nv;
    std::vector<unsigned> reverse;

    Bank(const Bytes& i,const Bytes& v,size_t indexStart=0)
        : indices(&i),vertices(&v),io(indexStart) {
        if (io) {
            require(io>=8);
            ni=read<unsigned>(i,io-8);
            nv=read<unsigned>(i,io-4);
            vo=io+4ull*ni;
        } else {
            ni=unsigned(i.size()/4);
            nv=unsigned(v.size()/20);
            vo=0;
        }
        require(io+4ull*ni<=i.size() && vo+20ull*nv<=v.size() && nv<10000000);
        reverse.assign(nv,~0u);
    }
};

inline Result base(const Bytes& meta,const Bytes& gym,const Bytes& assault,const Bytes& wall,
                   const Bytes& plants,const Bytes& cliff,const Bytes& entry) {
    scene::Reader r{meta};
    require(r.next()==0x31545345);
    unsigned g=r.next(), a=r.next(), nv=r.next(), ni=r.next();
    require(nv==5160608 && ni==17260875 && r.pos+nv<=meta.size() && g && a);
    auto trees0=trees::build(plants,assault);
    auto walls0=walls::build(cliff,wall);
    auto doors0=doors::build(entry,gym,assault);
    const Bytes empty;
    Bank banks[]={{gym,gym,g},{assault,assault,a},{walls0.indices,walls0.vertices},
                  {trees0.indices,trees0.vertices},{empty,doors0}};
    Result out;
    out.vertices.reserve(5730912*20);
    out.indices.reserve(21461418*4);
    out.vertices.resize(20ull*nv);
    const auto* origin=meta.data()+r.pos;
    r.pos+=nv;
    for (unsigned k=1;k<=5;++k) {
        auto& src=banks[k-1];
        for (unsigned i=0;i<nv;++i) if (origin[i]==k) {
            unsigned id=r.next();
            require(id<src.nv);
            src.reverse[id]=i;
            memcpy(out.vertices.data()+20ull*i,src.vertices->data()+src.vo+20ull*id,20);
        }
        if (k!=4) for (unsigned i=0;i<nv;++i) if (origin[i]==k)
            out.vertices[20ull*i+11]=r.get<unsigned char>();
    }
    for (unsigned i=0;i<nv;++i) {
        require(origin[i]<=5);
        if (origin[i]==0) {
            auto v=r.get<scene::Vertex>();
            memcpy(out.vertices.data()+20ull*i,v.data(),20);
        }
    }
    // Offsets behind the facade, preserving all original lighting and UVs.
    for (unsigned count=r.next();count;--count) {
        unsigned id=r.next();
        require(id<nv && (origin[id]==1 || origin[id]==2));
        size_t pos=20ull*id;
        auto v=read<scene::Vertex>(out.vertices,pos);
        for (int k:{0,4}) scene::set(v,k,scene::coord(v,k)+r.get<short>());
        memcpy(out.vertices.data()+pos,v.data(),20);
    }
    // Reuse original face ordering. Overrides handle vertices aliased by
    // deduplication or shared between multiple copies of the same tree.
    std::vector<std::pair<unsigned,unsigned>> patch;
    while (out.indices.size()<4ull*ni) {
        unsigned kind=r.get<unsigned char>(), n=r.next();
        require(kind<=4 && n && n%3==0 && n<=ni-out.indices.size()/4);
        size_t pos=out.indices.size();
        out.indices.resize(pos+4ull*n);
        if (!kind) {
            for (unsigned j=0;j<n;++j) {
                unsigned vertex=r.next();
                require(vertex<nv);
                memcpy(out.indices.data()+pos+4ull*j,&vertex,4);
            }
            continue;
        }
        auto& src=banks[kind-1];
        unsigned at=r.next(), count=r.next();
        require(at<=src.ni && n<=src.ni-at && count<=n);
        patch.clear();
        while (count--) {
            unsigned from=r.next(), to=r.next();
            require(from<src.nv && to<nv && origin[to]==kind);
            patch.push_back({from,src.reverse[from]});
            src.reverse[from]=to;
        }
        for (unsigned j=0;j<n;++j) {
            unsigned key=read<unsigned>(*src.indices,src.io+4ull*(at+j));
            require(key<src.nv && src.reverse[key]<nv);
            memcpy(out.indices.data()+pos+4ull*j,&src.reverse[key],4);
        }
        for (auto it=patch.rbegin();it!=patch.rend();++it)
            src.reverse[it->first]=it->second;
    }
    require(r.pos==meta.size());
    return out;
}

inline Result build(const std::vector<Bytes>& s,const std::vector<unsigned>& ids) {
    require(ids.size()==9);
    auto b=base(s[ids[0]],s[ids[1]],s[ids[2]],s[ids[3]],s[ids[4]],s[ids[5]],s[ids[6]]);
    auto append=[&](const auto& x) {
        b.indices.insert(b.indices.end(),x.indices.begin(),x.indices.end());
        b.vertices.insert(b.vertices.end(),x.vertices.begin(),x.vertices.end());
    };
    append(road::build(s[ids[7]],b.indices,b.vertices));
    append(dressing::build(s[ids[8]],b.indices,b.vertices));
    require(b.indices.size()==21461418*4 && b.vertices.size()==5730912*20);
    return b;
}
} // namespace trmod::homebuild::estate
