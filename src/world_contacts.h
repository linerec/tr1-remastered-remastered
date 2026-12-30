// Optional collision profiles for scenery baked straight into Home room triangles.
// Game thread only. World units, Y down. Never feed these back into GetFloor.
#pragma once
#include <cstdint>
#include <cmath>
#include <cstdio>
#include <vector>
#include <unordered_map>
#include <string>
#include <memory>
#include "home_furniture.h"

namespace trmod { namespace contacts {
using furniture::Point;
struct Strip { int32_t ax,az,bx,bz,top,bottom,radius,room; };
struct Header { uint32_t magic,phd,trg,count,hash; };
static_assert(sizeof(Strip)==32 && sizeof(Header)==20,"world_contacts.py");
inline uint32_t hashBytes(const void* ptr,size_t n,uint32_t h=2166136261u) {
    auto b=static_cast<const unsigned char*>(ptr);
    while(n--) h=(h ^ *b++) * 16777619u;
    return h;
}
#ifdef _WIN32
using File=std::unique_ptr<FILE,decltype(&std::fclose)>;
inline File openFile(const std::wstring& path) {
    FILE* f=nullptr;
    _wfopen_s(&f,path.c_str(),L"rb");
    return File(f,std::fclose);
}
// Sample the length and 33 evenly spaced pages. No streaming the whole TRG on restart.
inline uint32_t fingerprint(const std::wstring& path) {
    auto f=openFile(path);
    if(!f || std::fseek(f.get(),0,SEEK_END)) return 0;
    const long n=std::ftell(f.get());
    unsigned char page[4096];
    if(n<4096) return 0;
    uint32_t h=hashBytes(&n,sizeof n);
    for(int i=0;i<=32;++i) {
        if(std::fseek(f.get(),long((int64_t(n)-4096)*i/32),SEEK_SET) ||
           std::fread(page,1,sizeof page,f.get())!=sizeof page) return 0;
        h=hashBytes(page,sizeof page,h);
    }
    return h;
}
#endif
class Field {
    std::vector<Strip> list;
    std::unordered_map<uint64_t,std::vector<uint32_t>> cells;
    static int cell(int x) { return x>=0 ? x/2048 : -1 - int((-(int64_t(x)+1))/2048); }
    static uint64_t key(int r,int x,int z) {
        return (uint64_t(r)<<32)|(uint64_t(uint16_t(x))<<16)|uint16_t(z);
    }
public:
    bool active=false;
    size_t size() const {return list.size();}
    void clear() { list.clear(); cells.clear(); active=false; }
    // What the file knows of things that have been carried out: whole strips within the box, level units.
    int remove(int room,int x0,int z0,int x1,int z1) {
        int n=0;
        for(auto& s:list) if(s.room==room && s.ax>x0 && s.bx>x0 && s.ax<x1 && s.bx<x1 && s.az>z0 && s.bz>z0 && s.az<z1 && s.bz<z1) { s.top=s.bottom=-1000000; ++n; }
        return n;
    }
    // One more, of ours, after the file's own.
    void add(const Strip& s) {
        const uint32_t i=uint32_t(list.size());
        list.push_back(s);
        const int extra=s.radius+192;
        for(int x=cell((s.ax<s.bx?s.ax:s.bx)-extra);x<=cell((s.ax>s.bx?s.ax:s.bx)+extra);++x)
            for(int z=cell((s.az<s.bz?s.az:s.bz)-extra);z<=cell((s.az>s.bz?s.az:s.bz)+extra);++z)
                cells[key(s.room,x,z)].push_back(i);
        active=true;
    }
    bool load(FILE* f,uint32_t phd,uint32_t trg) {
        clear();
        Header hdr{};
        if(!phd || !trg || !f || std::fread(&hdr,sizeof hdr,1,f)!=1 ||
           hdr.magic!=0x314c4357u || hdr.phd!=phd || hdr.trg!=trg ||
           !hdr.count || hdr.count>200000) return false;
        std::vector<Strip> data(hdr.count);
        if(std::fread(data.data(),sizeof(Strip),hdr.count,f)!=hdr.count ||
           std::fgetc(f)!=EOF || hashBytes(data.data(),data.size()*sizeof(Strip))!=hdr.hash) return false;
        for(const auto& s:data) {
            if(s.room<0 || s.room>=253 || s.room==179 || s.radius<1 || s.radius>600 ||
               s.top< -100000 || s.bottom>100000 || s.bottom<=s.top ||
               std::fabs(double(s.ax))>2000000 || std::fabs(double(s.az))>2000000 ||
               std::fabs(double(s.bx)-s.ax)>4096 || std::fabs(double(s.bz)-s.az)>4096) return false;
        }
        list.swap(data);
        for(uint32_t i=0;i<hdr.count;++i) {
            const auto& s=list[i];
            const int extra=s.radius+192;
            for(int x=cell((s.ax<s.bx?s.ax:s.bx)-extra);x<=cell((s.ax>s.bx?s.ax:s.bx)+extra);++x)
                for(int z=cell((s.az<s.bz?s.az:s.bz)-extra);z<=cell((s.az>s.bz?s.az:s.bz)+extra);++z)
                    cells[key(s.room,x,z)].push_back(i);
        }
        active=true;
        return true;
    }
    // Deepest single contact. For a glancing stride the tangent remains untouched.
    bool push(int r,int y,double x,double z,int gap,double& px,double& pz) const {
        if(!active || r<0 || r>=253 || !(std::fabs(x)<2010000 && std::fabs(z)<2010000)) return false;
        auto it=cells.find(key(r,cell(int(std::floor(x))),cell(int(std::floor(z)))));
        if(it==cells.end()) return false;
        double best=0;
        for(auto id:it->second) {
            const auto& s=list[id];
            if(y<=s.top+12 || y>=s.bottom+680) continue;
            const double vx=s.bx-s.ax,vz=s.bz-s.az,l2=vx*vx+vz*vz;
            double t=l2 ? ((x-s.ax)*vx+(z-s.az)*vz)/l2 : 0;
            t=t<0 ? 0 : t>1 ? 1 : t;
            double nx=x-s.ax-t*vx,nz=z-s.az-t*vz;
            const double d2=nx*nx+nz*nz,reach=gap+s.radius;
            if(d2>=reach*reach) continue;
            const double dist=std::sqrt(d2),delta=reach-dist;
            if(delta<=best) continue;
            if(dist<1e-6) {
                nx=l2 ? -vz/std::sqrt(l2) : 1;
                nz=l2 ? vx/std::sqrt(l2) : 0;
            } else { nx/=dist; nz/=dist; }
            px=nx*(delta+.75); pz=nz*(delta+.75); best=delta;
        }
        return best>0;
    }
    Point move(const furniture::Track& old,int r,int y,Point goal) const {
        if(!active || r<0 || r>=253) return goal;
        const double dx=double(goal.x)-old.last.x,dz=double(goal.z)-old.last.z;
        const bool sweep=r==old.room && std::fabs(dx)<=512 && std::fabs(dz)<=512 &&
            std::fabs(double(y)-old.y)<=256;
        const int n=sweep ? 1+int((std::fabs(dx)+std::fabs(dz))/56) : 1;
        Point p=sweep ? old.last : goal, prev=p;
        for(int i=1;i<=n;++i) {
            Point target=i==n ? goal : Point{old.last.x+int(dx*i/n),old.last.z+int(dz*i/n)};
            Point q{p.x+(target.x-prev.x),p.z+(target.z-prev.z)};
            prev=target;
            double u=0,v=0;
            const int feet=i==n ? y : old.y+(y-old.y)*i/n;
            int pass=0;
            while(pass<4 && push(r,feet,q.x,q.z,112,u,v)) {
                q.x+=int(std::lround(u)); q.z+=int(std::lround(v)); ++pass;
            }
            if(pass==4 && push(r,feet,q.x,q.z,112,u,v)) return p;
            p=q;
        }
        return p;
    }
    bool blocked(const furniture::Track& t,int dx,int dz) const {
        if(!active) return false;
        const auto q=move(t,t.room,t.y,{t.last.x+dx,t.last.z+dz});
        const double x=double(q.x)-t.last.x,z=double(q.z)-t.last.z;
        return x*x+z*z<=36;
    }
};
inline Field& field() { static Field data; return data; }
}} // namespace trmod::contacts
