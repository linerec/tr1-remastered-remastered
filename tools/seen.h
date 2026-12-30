// Near meshes at rest. World owns its index. Build once, then query from any thread.
// seen::World w; w.load(file); auto h = w.ray({x,y,z},{u,v,w_end},seen::Firm);
// t runs from 0 to 1. The normal faces the ray's start. Coordinates in city units.
#pragma once
#include "../src/city_data.h"
#include <algorithm>
#include <cmath>

namespace trmod { namespace seen {
struct V {
    float x,y,z;
    float operator[](int k) const { return k==0 ? x : k==1 ? y : z; }
    V operator+(V b) const { return {x+b.x,y+b.y,z+b.z}; }
    V operator-(V b) const { return {x-b.x,y-b.y,z-b.z}; }
    V operator*(float s) const { return {x*s,y*s,z*s}; }
};
inline float dot(V a,V b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
inline V cross(V a,V b) { return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
inline V unit(V a) { return a*(1.f/sqrtf((std::max)(1e-25f,dot(a,a)))); }
inline V lower(V a,V b) { return {(std::min)(a.x,b.x),(std::min)(a.y,b.y),(std::min)(a.z,b.z)}; }
inline V upper(V a,V b) { return {(std::max)(a.x,b.x),(std::max)(a.y,b.y),(std::max)(a.z,b.z)}; }
inline V mul(V a,V b) { return {a.x*b.x,a.y*b.y,a.z*b.z}; }
inline V mag(V a) { return {fabsf(a.x),fabsf(a.y),fabsf(a.z)}; }
struct Bounds {
    V lo{1e9f,1e9f,1e9f}, hi{-1e9f,-1e9f,-1e9f};
    void add(V p) { lo=lower(lo,p); hi=upper(hi,p); }
    bool overlaps(Bounds b) const {
        return lo.x<=b.hi.x && hi.x>=b.lo.x && lo.z<=b.hi.z && hi.z>=b.lo.z && lo.y<=b.hi.y && hi.y>=b.lo.y;
    }
};
enum Mask : unsigned { Firm=1, Leaf=2, Fabric=4, Water=8, Pane=16, Print=32, Wire=64, All=127 };
enum Source { Chunk, Front, Prop };
struct Hit {
    float t=1; V at{},normal{};
    int row=-1,mat=-1,mesh=-1;
    Source source=Chunk;
    explicit operator bool() const { return row>=0; }
};
struct Instance {
    V p,x,y,z,ix,iy,iz;
    int mesh,row;
    Source source;
    unsigned type=0;
    unsigned char mats[4]={};
    V turn(V a) const { return x*a.x+y*a.y+z*a.z; }
    V undo(V a) const { return {dot(ix,a),dot(iy,a),dot(iz,a)}; }
    V normal(V n) const { return unit(ix*n.x+iy*n.y+iz*n.z); }
    int material(int m) const { return m<4 ? mats[m] : m; }
};
struct Face { V a,b,c; int mat; };
struct Node { Bounds box; int end,first; };  // skip to end on miss, first < 0 for a branch
struct Item { Bounds box; int id; };
struct Ray {
    V a,d,inv;
    static float recip(float f) { return fabsf(f)>1e-18f ? 1/f : 1e25f; }
    Ray(V p,V v) : a(p), d(v), inv{recip(v.x),recip(v.y),recip(v.z)} {}
    bool reaches(Bounds box,float t) const {
        V b=mul(box.lo-a,inv), c=mul(box.hi-a,inv), l=lower(b,c), h=upper(b,c);
        return (std::max)((std::max)(0.f,l.x),(std::max)(l.y,l.z)) <=
               (std::min)((std::min)(t,h.x),(std::min)(h.y,h.z));
    }
    float meets(const Face& f) const {
        V u=f.b-f.a,v=f.c-f.a,r=cross(d,v),s=a-f.a;
        float det=dot(u,r);
        if(fabsf(det)<1e-9f) return -1;
        float b=dot(s,r)/det;
        if(b<-.000002f || b>1.000002f) return -1;
        V q=cross(s,u);
        float c=dot(d,q)/det;
        return c>=-.000002f && b+c<=1.000002f ? dot(v,q)/det : -1.f;
    }
};
class World {
    std::vector<Node> nodes;
    std::vector<Face> faces;
    std::vector<int> roots;
    int root=-1;
    static std::vector<std::string> names(const city::File& file,const char* key) {
        size_t n;
        const char* p=file.get<char>(key,n);
        std::vector<std::string> out;
        while(n) {
            size_t k=strnlen(p,n);
            out.emplace_back(p,k);
            if(k==n) break;
            n-=k+1; p+=k+1;
        }
        return out;
    }
    static unsigned group(const std::string& s) {
        if(s=="leaves" || s=="flowers" || s=="weed" || s=="ivy" || s.find("shrub_")==0 || s.find("rose_")==0) return Leaf;
        if(s=="fabric" || s=="cloth" || s=="net") return Fabric;
        if(s=="water") return Water;
        if(s=="glass" || s=="shop" || s=="carglass" || s=="stained") return Pane;
        if(s=="poster" || s=="paintline" || s=="tree_ground" || s=="ground_edge" || s.find("marks")!=s.npos) return Print;
        if(s=="wire" || s=="fence_mesh") return Wire;
        return Firm;
    }
    // Split spatially, then store leaves contiguously. One tree per mesh, one over placements.
    int build(Item* from,int n,int offset,int leaf,int depth=0) {
        Bounds box;
        for(int i=0;i<n;++i) { box.add(from[i].box.lo); box.add(from[i].box.hi); }
        int k=int(nodes.size());
        nodes.push_back({box,0,-1});
        if(n<=leaf) nodes[k].first=offset;
        else {
            V span=box.hi-box.lo;
            int axis=span.x>span.z ? 0 : 2;
            if(span.y>span[axis]) axis=1;
            float mid=box.hi[axis]+box.lo[axis];
            int m=int(std::partition(from,from+n,[&](const Item& it) {
                return it.box.lo[axis]+it.box.hi[axis]<mid;
            })-from);
            if(m==n || !m || depth>=32) m=n/2;
            build(from,m,offset,leaf,depth+1);
            build(from+m,n-m,offset+m,leaf,depth+1);
        }
        nodes[k].end=int(nodes.size());
        if(n<=leaf) nodes[k].end=-n;
        return k;
    }
    int finish(int k) const { return nodes[k].end<0 ? k+1 : nodes[k].end; }
public:
    std::vector<std::string> materials,props;
    std::vector<unsigned> groups;
    std::vector<Instance> instances;
    int firstProp=0;
    size_t triangles() const { return faces.size(); }
    unsigned mask(const Instance& t,int m) const {
        return t.type ? t.type : unsigned(m)<groups.size() ? groups[m] : Firm;
    }
    bool load(const city::File& file) {
        *this=World{};
        size_t nv,ni,nm,ng,no,nc,nt,nf,ns;
        auto v=file.get<city::Vertex>("VERT",nv);
        auto ix=file.get<uint32_t>("INDX",ni);
        auto mesh=file.get<city::Mesh>("MESH",nm);
        auto grid=file.get<uint16_t>("GRID",ng);
        auto owner=file.get<uint32_t>("CELL",no);
        auto ch=file.get<city::Chunk>("CHNK",nc);
        auto prop=file.get<city::Thing>("THNG",nt);
        auto facade=file.get<city::Facade>("FACD",nf);
        auto size=file.get<float>("MODS",ns);
        firstProp=int(file.first_prop);
        materials=names(file,"MATS"); props=names(file,"PNAM");
        for(auto& s:materials) groups.push_back(group(s));
        if(ns<2*file.first_prop || no!=ng || !nm || props.size()<file.first_chunk-file.first_prop) return false;
        roots.resize(nm,-1);
        size_t count=0;
        for(size_t i=0;i<nm;++i) count+=mesh[i].count[0]/3;
        faces.reserve(count); nodes.reserve(count/2+2*(nt+ng+nc));
        std::vector<Item> items;
        for(size_t i=0;i<nm;++i) {
            auto& m=mesh[i];
            if(!m.count[0]) continue;
            items.clear();
            auto point=[&](int j) {
                auto p=v[m.base+ix[j]].p;
                float scale=i>=file.first_chunk ? 2.f : m.scale;
                return V{p[0]*scale,p[1]*scale,p[2]*scale};
            };
            for(int j=int(m.first[0]);j+2<int(m.first[0]+m.count[0]);j+=3) {
                Bounds box;
                box.add(point(j)); box.add(point(j+1)); box.add(point(j+2));
                items.push_back({box,j});
            }
            if(items.empty()) continue;
            roots[i]=build(items.data(),int(items.size()),int(faces.size()),6);
            for(auto& it:items) {
                int j=it.id;
                faces.push_back({point(j),point(j+1),point(j+2),v[m.base+ix[j]].mat});
            }
        }
        items.clear();
        std::vector<Instance> list;
        auto add=[&](Instance t) {
            if(roots[t.mesh]<0) return;
            t.ix=t.x*(1/dot(t.x,t.x)); t.iy=t.y*(1/dot(t.y,t.y)); t.iz=t.z*(1/dot(t.z,t.z));
            auto b=nodes[roots[t.mesh]].box;
            V h=(b.hi-b.lo)*.5f, c=t.p+t.turn((b.hi+b.lo)*.5f);
            V r=mag(t.x)*h.x+mag(t.y)*h.y+mag(t.z)*h.z+V{.1f,.1f,.1f};
            items.push_back({{c-r,c+r},int(list.size())});
            list.push_back(t);
        };
        int side=int(file.size/file.chunk);
        for(int i=0;i<int(nc);++i) {
            float step=file.chunk*1024.f;
            Instance t{};
            t.p={(i/side+.5f)*step,float(int32_t(file.middle)),(i%side+.5f)*step};
            t.x={1,0,0}; t.y={0,1,0}; t.z={0,0,1};
            t.source=Chunk; t.row=i; t.mesh=int(ch[i].mesh);
            for(int k=0;k<4;++k) t.mats[k]=uint8_t(k);
            add(t);
        }
        for(int i=0;i<int(ng);++i) if(grid[i]!=65535) {
            auto& f=facade[owner[i]];
            Instance t{};
            int m=grid[i], j=i-int(f.grid);
            if(!f.cols || j<0 || size[m*2]<=0 || size[m*2+1]<=0 || f.cell[0]<=0 || f.cell[1]<=0) continue;
            V along{f.along[0],0,f.along[1]};
            t.p=V{f.o[0],f.o[1]+(j/f.cols)*f.cell[1],f.o[2]}+along*((j%f.cols+.5f)*f.cell[0]);
            t.x=along*(f.cell[0]/size[m*2]); t.y={0,f.cell[1]/size[m*2+1],0}; t.z={along.z,0,-along.x};
            t.source=Front; t.row=int(owner[i]); t.mesh=m;
            memcpy(t.mats,f.mats,4); t.mats[3]=t.mats[2];
            add(t);
        }
        for(int i=0;i<int(nt);++i) {
            auto& q=prop[i];
            if(q.reach<=0 || !q.scale) continue;
            Instance t{};
            float a=q.yaw*(6.28318531f/65536.f), s=sinf(a), c=cosf(a), r=q.scale/4096.f;
            t.p={q.p[0],q.p[1],q.p[2]};
            t.x={r*c,0,r*s}; t.y={0,r,0}; t.z={r*s,0,-r*c};
            if(mesh[q.mesh].flags&4) {
                V z=unit({0,int8_t(q.seed>>16)/256.f,1});
                V y=unit(cross(z,{1,int8_t(q.seed>>24)/256.f,0}));
                V x=t.turn(cross(y,z));
                y=t.turn(y); z=t.turn(z);
                t.x=x; t.y=y; t.z=z;
            }
            t.source=Prop; t.row=i; t.mesh=q.mesh;
            std::fill_n(t.mats,4,uint8_t(53));
            auto& name=props[q.mesh-firstProp];
            if(name.find("wire_")!=name.npos || name.find("cable.")!=name.npos || name.find("wire.")!=name.npos) t.type=Wire;
            if((mesh[q.mesh].flags&0x210000)==0x200000) t.type=Print;
            add(t);
        }
        if(items.empty()) return false;
        root=build(items.data(),int(items.size()),0,1);
        instances.reserve(list.size());
        for(auto& it:items) instances.push_back(list[it.id]);
        return true;
    }
    // Broad phase for a short sweep. Possible triangles in city coordinates.
    template<class Visit> void nearBox(V p,V half,unsigned filter,Visit visit) const {
        if(root<0) return;
        Bounds query{p-half,p+half};
        for(int i=root,end=finish(root);i<end;) {
            auto& node=nodes[i];
            if(!node.box.overlaps(query)) { i=finish(i); continue; }
            ++i;
            if(node.first<0) continue;
            auto& t=instances[node.first];
            if(t.type && !(filter&t.type)) continue;
            V c=t.undo(p-t.p),r{dot(mag(t.ix),half),dot(mag(t.iy),half),dot(mag(t.iz),half)};
            Bounds box{c-r,c+r};
            int k=roots[t.mesh];
            for(int stop=finish(k);k<stop;) {
                auto& n=nodes[k];
                if(!n.box.overlaps(box)) { k=finish(k); continue; }
                ++k;
                if(n.first<0) continue;
                for(int j=n.first;j<n.first-n.end;++j) {
                    auto& f=faces[j];
                    int m=t.material(f.mat);
                    if(!(filter&mask(t,m))) continue;
                    Bounds b;
                    b.add(f.a); b.add(f.b); b.add(f.c);
                    if(box.overlaps(b)) visit(t,Face{t.p+t.turn(f.a),t.p+t.turn(f.b),t.p+t.turn(f.c),m});
                }
            }
        }
    }
    // All intersections. Callback may shorten the remaining segment.
    template<class Visit> void trace(V a,V b,unsigned filter,Visit visit) const {
        if(root<0) return;
        Ray world(a,b-a);
        float limit=1;
        for(int i=root,end=finish(root);i<end;) {
            auto& node=nodes[i];
            if(!world.reaches(node.box,limit)) { i=finish(i); continue; }
            ++i;
            if(node.first<0) continue;
            auto& t=instances[node.first];
            if(t.type && !(filter&t.type)) continue;
            Ray local(t.undo(a-t.p),t.undo(world.d));
            int k=roots[t.mesh];
            for(int stop=finish(k);k<stop;) {
                auto& n=nodes[k];
                if(!local.reaches(n.box,limit)) { k=finish(k); continue; }
                ++k;
                if(n.first<0) continue;
                for(int j=n.first;j<n.first-n.end;++j) {
                    auto& f=faces[j];
                    float u=local.meets(f);
                    if(u<0 || u>limit) continue;
                    int m=t.material(f.mat);
                    if(filter&mask(t,m)) visit(t,f,m,u,limit);
                }
            }
        }
    }
    Hit ray(V a,V b,unsigned filter=Firm) const {
        Hit hit;
        trace(a,b,filter,[&](const Instance& t,const Face& f,int m,float u,float& limit) {
            V n=t.normal(cross(f.b-f.a,f.c-f.a));
            hit={u,a+(b-a)*u,dot(n,b-a)>0 ? n*(-1) : n,t.row,m,t.mesh,t.source};
            limit=u;
        });
        return hit;
    }
};
} }
