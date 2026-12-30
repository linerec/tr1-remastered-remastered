#pragma once
#include "boat_sim.h"
#include "kept_file.h"
#include <cmath>
#include <cstring>

namespace trmod::boat {
constexpr float berthX=339*block,berthZ=251.35f*block,berthYaw=1.4128f;
struct Logbook {
    uint32_t magic=0x54414f42,version=1;
    float x=berthX,z=berthZ,yaw=berthYaw;
    uint32_t loan=0,lamps=0,best[3]={},gaps=0;
    uint32_t check=0;
    uint32_t sum() const {
        auto p=reinterpret_cast<const unsigned char*>(this);
        uint32_t h=2166136261u;
        for(size_t i=0;i<sizeof(*this)-sizeof(check);++i) h=(h^p[i])*16777619u;
        return h;
    }
    static kept::Looks inspect(const std::vector<uint8_t>& data) {
        if(data.size()>sizeof(Logbook)) return kept::Later;
        if(data.size()!=sizeof(Logbook)) return kept::Broken;
        Logbook b;
        std::memcpy(&b,data.data(),sizeof b);
        if(b.version>1) return kept::Later;
        return b.magic==0x54414f42 && b.version==1 && b.check==b.sum() && b.loan<=1 && b.lamps<=1 &&
            b.x>=0 && b.x<1024*block && b.z>=0 && b.z<1024*block && std::isfinite(b.yaw) ? kept::Whole:kept::Broken; // JOY grid
    }
};
static_assert(sizeof(Logbook)==48);
inline bool reach(const Hull& s,float x,float y,float z,bool swimming) {
    float f=std::sin(s.yaw),g=std::cos(s.yaw);
    float a=(x-s.x)*f+(z-s.z)*g,b=(x-s.x)*g-(z-s.z)*f;
    if(std::abs(s.speed)>2.3f || s.flying) return false;
    if(swimming) return std::abs(b)<1.75f && a<-2.35f && a>-5.45f && std::abs(y-s.y)<1.6f;
    return std::abs(a)<=4.6f && std::abs(b)<3.22f && y>=s.y-.55f && y<=s.y+2.22f;
}
}
