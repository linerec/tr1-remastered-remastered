#include "../src/city_beach.h"
#include "../src/shore_life.h"
#include "../src/tide.h"
#include "../src/sea_glow.h"
#include "../src/city_people.h"
#include "../src/city_data.h"
#include "../src/year_models.h"
#include "../src/year_gl.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <chrono>

namespace trmod {
namespace year {
}
namespace city {
float bed[800][201];
bool sample=false;
bool (*terrain)(float,float,float,Ground&)=nullptr;
bool ground(float x,float y,float z,Ground& g) {
    if(terrain) return terrain(x,y,z,g);
    float u=x/1024, v=z/1024;
    float d=(u-beach::wall(v))/beach::K;
    g={d<0 ? 0 : kWater+434*(.74f-.016f*d),1,false,false};
    if(sample && u>=330 && u<380 && v>=0 && v<99 && d>=0) {
        float i=(u-330)*4,j=v*8;
        float a=i-int(i),b=j-int(j);
        auto* p=&bed[int(j)][int(i)];
        g.height=a>b ? (1-a)*p[0]+(a-b)*p[1]+b*p[202] : (1-b)*p[0]+(b-a)*p[201]+a*p[202];
    }
    return true;
}
uint16_t beach_look(const char*,uint32_t seed) {return uint16_t(seed);}
uint16_t people_beach_wears(unsigned,uint32_t) {return 0;}
float people_height(unsigned) {return 1.7f;}
float people_beach_lasts(unsigned,Beach) {return 0;}
bool shape_file(ShapeFile&) {return false;}
File* source=nullptr;
const void* section(const char* tag,size_t& bytes) {
    bytes=0;
    return source ? source->get<uint8_t>(tag,bytes) : nullptr;
}
void origin(double* p) {p[0]=p[1]=p[2]=0;}
}
namespace yeargl {
int add(const kit::Mesh& m) {
    assert(!m.i.empty());
    for(auto i:m.i) assert(i<m.v.size());
    for(auto& v:m.v) for(float q:v.p) assert(std::isfinite(q));
    return 1;
}
int picture(int,int,const uint32_t*) {return 1;}
}
namespace yearplace {
float floor(float x,float z) {
    city::Ground g;
    city::ground(x,0,z,g);
    return g.height;
}
}
namespace yearshow {
using namespace kit;
using namespace yearmodel;
constexpr float M_=434, B=1024, kPi=3.14159265f;
uint32_t mix(uint32_t k) {k^=k>>15;k*=2246822519u;k^=k>>13;k*=3266489917u;return k^(k>>16);}
float roll(uint32_t k) {return float(mix(k)&65535)/65535.f;}
float toward(V3 a,V3 b) {return std::atan2(b.x-a.x,b.z-a.z);}
void (*ears)(const char*,const float*,float)=nullptr;
struct Stage {
    float ex=B*341,ez=B*43,warm=25,hour=12,rain=0,wind=.25f,from[2]={.8f,.6f};
    int day=220,week=5;
    bool b=false;
    double t=0;
    bool animals=false;
    uint32_t seeds[702]{};
    int things=0;
    yeargl::Item item;
    std::vector<city::Person> folk;
    bool between(float a,float c) const {return hour>=a && hour<c;}
    float far_(float x,float z) const {return std::hypot(x-ex/B,z-ez/B);}
    V3 at(float x,float z) const {return {x*B,yearplace::floor(x*B,z*B),z*B};}
    yeargl::Item* add(Id,V3,const Mat& = {},uint32_t = 0,int = -1) {++things;return &item;}
    void pole(V3,V3,float,uint32_t) {++things;}
    void noise(const char*,V3,float,float,uint32_t) {}
    void soft(V3,float,float,float,float) {}
    void light(V3,float,uint32_t,float) {}
    void person(const char* kind,uint32_t seed,V3 p,float yaw,city::Act act,uint8_t flags,float step,uint8_t beach=0) {
        assert(std::isfinite(p.x+p.y+p.z+yaw+step));
        city::Person q{};
        q.now.p[0]=p.x;q.now.p[1]=p.y;q.now.p[2]=p.z;
        q.now.act=act;q.now.flags=flags;q.now.yaw=yaw;
        q.now.walked=step; q.now.beach=beach;
        q.look=uint16_t(seed); q.wears=uint16_t(*kind);
        if (!strcmp(kind,"dog") && !animals) return;
        seeds[folk.size()]=seed;
        folk.push_back(q);
    }
};
#include "../src/city_beach_show.inl"
}
}
