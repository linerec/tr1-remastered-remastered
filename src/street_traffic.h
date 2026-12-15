// Westborough traffic and physical actors. Only enabled with the matching Home data.
#pragma once
#include <cstdint>
#include <initializer_list>
#include <cmath>
#include <cstdio>
#include <cstring>
namespace trmod { namespace street {
constexpr int firstCar=84,lastCar=129, wagon=239,people=168;
constexpr float pi=3.14159265f;
struct Spec {
    float width,front,rear,axle,track,tyre,top,power,door,seat,clearance,camera;
};
inline Spec spec(int model){
    // Half-width, bumper offsets, half wheelbase and driver position in level units.
    switch(model){
    case 137:return {385,932,932,586,337,136,199,3.5f,798,108,825,2860};
    case 138:return {484,1378,1378,870,430,156,144,2.3f,890,945,1710,4420};
    case 139:return {376,881,881,555,324,136,226,4.2f,788,102,703,2790};
    case 182:return {170,493,493,322,120,145,210,5.6f,512,0,760,1400};
    default:return {399,840,930,531,333,174,207,3.65f,813,0,950,2910};
    }
}
inline bool fleet(int item){return item>=firstCar&&item<=lastCar;}
inline bool trafficModel(int oid){return oid>=137&&oid<=139;}
struct Pose {float x,y,z,yaw;};
struct Local {float u,v;};
inline Local relative(Pose p,float x,float z){
    const float c=std::cos(p.yaw),s=std::sin(p.yaw);
    return {(x-p.x)*c-(z-p.z)*s,(x-p.x)*s+(z-p.z)*c};
}
inline float gap(const Spec& b, Local l){
    const float u=std::fmax(0.f,std::fabs(l.u)-b.width);
    const float v=std::fmax(0.f,std::fmax(l.v-b.front,-l.v-b.rear));
    return std::sqrt(u*u+v*v);
}
inline bool reachable(Pose p,int oid,float x,float y,float z,int* side=nullptr){
    Local q=relative(p,x,z);
    Spec b=spec(oid);
    if(side)*side=q.u<0?-1:1;
    if(std::fabs(y-p.y)>=200 || (oid==140&&q.u<0))return false;
    return std::fabs(q.u)>b.width-122 && std::fabs(q.u)<b.door+(oid==140?310:480) &&
           std::fabs(q.v-b.seat)<(oid==138?640.f:535.f);
}
struct Contact {float vx,vz,speed,side;};
inline bool swept(Pose a,Pose b,int model,float x,float y,float z,Contact& hit){
    const float dx=b.x-a.x,dz=b.z-a.z;
    const float d2=dx*dx+dz*dz;
    if(d2<1.f||std::fabs(y-b.y)>420 || std::fabs(x-b.x)>2200 || std::fabs(z-b.z)>2200)return false;
    const Spec box=spec(model);
    const Local prev=relative(a,x,z),next=relative(b,x,z);
    constexpr float radius=145;
    float lo=0,hi=1;
    auto slab=[&](float start,float end,float lower,float upper){
        const float delta=end-start;
        if(std::fabs(delta)<.0001f)return start>=lower && start<=upper;
        const float p=(lower-start)/delta,q=(upper-start)/delta;
        lo=std::fmax(lo,std::fmin(p,q));hi=std::fmin(hi,std::fmax(p,q));
        return lo<=hi;
    };
    if(!slab(prev.u,next.u,-box.width-radius,box.width+radius)||
       !slab(prev.v,next.v,-box.rear-radius,box.front+radius))return false;
    if(gap(box,prev)<radius && gap(box,next)>gap(box,prev)+.5f)return false;
    float speed=std::sqrt(d2);
    hit={dx/speed,dz/speed,speed,(prev.u<0?-1.f:1.f)*((dx*std::sin(b.yaw)+dz*std::cos(b.yaw))<0?-1.f:1.f)};
    return true;
}
inline int damage(float speed,int model){
    if(speed<12)return 0;
    const float mass=model==182?.68f:model==138?1.28f:1.f;
    return int(std::fmin(100.f,std::round((4.f+.19f*speed+.0037f*speed*speed)*mass)));
}
struct Bone {int16_t parent,x,y,z;};
struct Rig {
    uint16_t n;
    uint8_t joint[14];
    Bone bones[27];
};
struct Slot {uint16_t oid,anim;};
struct State {
    bool ready;
    int active,model,offer,blocked;
    float drag;
    bool parked[240];
    int wait[240];
    Slot slots[240];
    Rig rigs[190];
};
inline State& state(){static State s{};return s;}
inline void reset(){
    auto& s=state();
    std::memset(&s,0,sizeof(s));
    s.active=-1;
}
inline bool owned(int i){
    auto& s=state();
    return s.ready&&fleet(i)&&(s.active==i||s.parked[i]);
}
inline bool person(int i){return state().ready&&i>=0&&i<240&&state().slots[i].anim!=0;}
// GYM.DRV contains fixed-size skeleton mappings and one private animation number per NPC.
inline bool read(FILE* f,long pdpBytes){
    reset();
    auto& s=state();
    auto get=[&](void* buf,size_t n){return std::fread(buf,1,n,f)==n;};
    char magic[4];uint32_t size=0;uint16_t count=0,n=0;
    if(!get(magic,4)||std::memcmp(magic,"PHY2",4)||!get(&size,4)||size!=uint32_t(pdpBytes)||
       !get(&count,2)||count!=40||!get(&n,2)||n!=people)return false;
    for(int k=0;k<count;k++){
        uint16_t m=0;
        if(!get(&m,2)||m>=190||s.rigs[m].n)return false;
        auto& r=s.rigs[m];
        if(!get(&r.n,2)||r.n<14||r.n>27||!get(r.joint,14)||r.joint[0]!=0)return false;
        for(auto j:r.joint)if(j>=r.n)return false;
        for(int i=1;i<r.n;i++)
            if(!get(r.bones+i,8)||r.bones[i].parent<0||r.bones[i].parent>=i)return false;
    }
    for(int i=0;i<n;i++){
        uint16_t item,oid,anim;
        if(!get(&item,2)||!get(&oid,2)||!get(&anim,2)||oid>=190||!s.rigs[oid].n||
           item>=239||s.slots[item].anim||anim!=1228+i)return false;
        s.slots[item]={oid,anim};
    }
    return true;
}
} // street
void street_contact(int item,int model,street::Pose before,street::Pose after,bool player);
}
