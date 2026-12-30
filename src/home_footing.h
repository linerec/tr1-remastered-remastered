// JOY home: the HD lawn, path and pier against their sector floors.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <unordered_map>
#include <vector>

namespace trmod { namespace country {
struct Footing {
    struct Corner { int32_t x, y, z; };
    struct Plane { int32_t room; Corner a, b, c; };
    static_assert(sizeof(Plane)==40, "footing.py");
    std::vector<Plane> planes;
    std::unordered_map<uint32_t,std::vector<uint32_t>> cells;
    bool used[256]={};

    static uint32_t key(int r,int x,int z) {
        return (uint32_t(r)<<24) | (uint32_t(x>>10)&4095)<<12 | (uint32_t(z>>10)&4095);
    }
    bool load(const uint8_t* p,size_t n) {
        if (!n || n%sizeof(Plane) || n/sizeof(Plane)>200000 || !planes.empty()) return false;
        planes.resize(n/sizeof(Plane));
        std::memcpy(planes.data(),p,n);
        for (uint32_t i=0;i<planes.size();++i) {
            const auto& t=planes[i];
            if (t.room<0 || t.room>=253) return false;
            int x0=t.a.x,x1=x0,z0=t.a.z,z1=z0;
            for (auto c:{t.a,t.b,t.c}) {
                if (c.x< -1000000 || c.x>1000000 || c.z< -1000000 || c.z>1000000 ||
                    c.y< -32768 || c.y>32767) return false;
                x0=(std::min)(x0,c.x); x1=(std::max)(x1,c.x);
                z0=(std::min)(z0,c.z); z1=(std::max)(z1,c.z);
            }
            if (x1-x0>2048 || z1-z0>2048) return false;
            used[t.room]=true;
            for (int x=x0&~1023;x<=x1;x+=1024)
                for (int z=z0&~1023;z<=z1;z+=1024) cells[key(t.room,x,z)].push_back(i);
        }
        return true;
    }

    int floor(int r,int x,int z,int ground) const {
        if (r<0 || r>=256 || !used[r]) return ground;
        auto it=cells.find(key(r,x,z));
        if (it==cells.end()) return ground;
        int best=ground;
        bool found=false;
        for (auto i:it->second) {
            const auto& t=planes[i];
            const double ax=double(x)-t.a.x,az=double(z)-t.a.z;
            const double bx=t.b.x-t.a.x,bz=t.b.z-t.a.z,cx=t.c.x-t.a.x,cz=t.c.z-t.a.z;
            const double d=cx*bz-cz*bx,u=cx*az-cz*ax,v=ax*bz-az*bx;
            if (d<=0 || u<0 || v<0 || u+v>d) continue;
            const int y=t.a.y+int(std::lround((u*(t.b.y-t.a.y)+v*(t.c.y-t.a.y))/d));
            // Never borrow the ground under a platform or change a wall into a step.
            if (std::fabs(double(y)-ground)>128 || (found && y>=best)) continue;
            best=y;
            found=true;
        }
        return best;
    }
};
} }
