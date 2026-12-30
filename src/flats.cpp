#include "shore_life.h"
#include "city_data.h"
#include "tide.h"
#include <algorithm>
#include <cmath>
#include <mutex>
#include <cstring>

namespace trmod::flats {
using Grid=sand::Shore;
bool Bed::read(const city::File& file) {
    shore.read(file);
    size_t a,b;
    grains=file.get<Grain>("RUNL",a);
    join=file.get<short>("JOIN",b);
    if (!shore.y || !shore.outer.y || !grains || !join || a!=Grid::width*Grid::rows || b!=Grid::rows-1) return false;
    for (size_t j=0;j<b;j++) if (join[j]<1 || join[j]>=Grid::cols) return false;
    return true;
}
const Grain& Bed::at(float x,float z) const {
    static const Grain empty{};
    if (!grains || !shore.covers(x,z)) return empty;
    return grains[int(x/256-1312+.5f)*Grid::rows+int(z/128+.5f)];
}
float Bed::pool(float x,float z) const {
    if (!grains || !shore.covers(x,z)) return 0;
    float u=x/256-1312,v=z/128;
    int i=int(u),j=int(v);
    const auto* p=grains+i*Grid::rows+j;
    float f=u-i,g=v-j;
    return (1-std::max(f,g))*p->depth+std::max(f-g,0.f)*p[Grid::rows].depth+
           std::max(g-f,0.f)*p[1].depth+std::min(f,g)*p[Grid::rows+1].depth;
}
void form(const Bed& bed,std::vector<Corner>& vertices,std::vector<unsigned>& index) {
    constexpr int m=Grid::rows,w=Grid::width,lap=16;       // it begins nine metres inside the town's own sand, and they dissolve into one another
    std::vector<int> used(w*m,-1);
    auto point=[&](int i,int j){
        int& k=used[i*m+j];
        if (k>=0) return k;
        const Grain& g=bed.grains[i*m+j];
        auto h=[&](int x,int z){return float(bed.shore.height(std::clamp(x,0,w-1),std::clamp(z,0,m-1)));};
        k=int(vertices.size());
        float edge=(i-bed.join[std::min(j,m-2)]+lap)*256/434.f;
        vertices.push_back({{(i+1312)*256.f,h(i,j),j*128.f,g.depth/434.f},
            {(h(i-1,j)-h(i+1,j))/512,1,(h(i,j-1)-h(i,j+1))/256,edge},
            {g.bar/255.f,g.rock/255.f,g.shell/255.f,tide::share(328+i*.25f,j*.125f)}});
        return k;
    };
    for (int j=0;j<m-1;j++) for (int i=std::max(1,bed.join[j]-lap);i<w-1;i++) {
        auto h=[&](int x,int z){return bed.shore.height(x,z);};
        if (h(i,j)==-4260 && h(i+1,j)==-4260 && h(i,j+1)==-4260 && h(i+1,j+1)==-4260) continue;
        unsigned a=point(i,j),b=point(i+1,j),c=point(i+1,j+1),d=point(i,j+1);
        for (unsigned q:{a,b,c,a,c,d}) index.push_back(q);
    }
}
// Last crossing of each 3 cm contour, in town hours. Reconstruct on
// arrival as well as after a jump in the clock.
void exposure(float* age,int day,float hour) {
    int k=0;
    float prev=tide::level(day,hour);
    for(int i=0;i<=180 && k<96;i++) {
        float ago=i/20.f,level=tide::level(day,hour-ago);
        while(k<96 && level>=k*.03f-2.1f) {
            age[k]=i ? ago-.05f*std::clamp((level-(k*.03f-2.1f))/std::max(.00001f,level-prev),0.f,1.f) : 0;
            ++k;
        }
        prev=level;
    }
    while(k<96) age[k++]=9;
}
namespace {
std::mutex gate;
Mark pending[48];
int count;
std::vector<Mark> tracks;
}
void wheels(const float* p,float dx,float dz,float width) {
    float d=std::hypot(dx,dz);
    if (d<5 || d>1400 || p[0]<345*1024 || p[0]>=424*1024 || p[2]<0 || p[2]>131072 || p[1]>-1900) return;
    shore::spray(p[0],p[2],dx,dz);
    std::lock_guard<std::mutex> lock(gate);
    for(int s=-1;s<=1;s+=2) {
        for(float t=0;t<d && count<48;t+=85)
            pending[count++]={p[0]+(s*width*dz-t*dx)/d,p[2]-(s*width*dx+t*dz)/d,40+std::atan2(dx,dz),0};
        if(width==0) break;
    }
}
void step(float x,float z,float angle,float time) {
    if (x<345*1024 || x>=424*1024 || z<0 || z>=128*1024) return;
    int i=int(x/128)&255,j=int(z/128)&255;
    if (tracks.empty()) tracks.resize(across*along);
    auto& old=tracks[j*across+i];
    if(angle>55 && old.angle<55 && time-old.time<130 &&
        std::abs(x-old.x)<128 && std::abs(z-old.z)<128) return;
    old={x,z,angle,time};
}
const Mark* marks(float time) {
    static float last=-1;
    if (tracks.empty()) tracks.resize(across*along);
    if (time<last || time-last>6) std::fill(tracks.begin(),tracks.end(),Mark{});
    last=time;
    std::lock_guard<std::mutex> lock(gate);
    for(int i=0;i<count;i++) step(pending[i].x,pending[i].z,pending[i].angle,time);
    count=0;
    return tracks.data();
}
#include "flat_shaders.inl"
}
