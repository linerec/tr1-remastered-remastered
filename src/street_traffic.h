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
    case 119:return {428,895,895,530,355,148,285,6.8f,805,30,680,2720};
    case 137:return {385,932,932,586,337,136,199,3.5f,798,108,825,2860};
    case 138:return {484,1378,1378,870,430,156,144,2.3f,890,945,1710,4420};
    case 139:return {376,881,881,555,324,136,226,4.2f,788,102,703,2790};
    case 118:return {124,370,370,223,90,146,108,2.1f,338,0,760,1480};
    case 182:return {170,493,493,322,120,145,210,5.6f,512,0,760,1400};
    default:return {399,840,930,531,333,174,207,3.65f,813,0,950,2910};
    }
}
inline bool fleet(int item){return item>=firstCar&&item<=lastCar;}
inline bool trafficModel(int oid){return oid>=137&&oid<=139;}
// Leave room for the skeleton and camera motion below the 128-block
// wrap of the fixed-point transform. Subtract in double even on long streets.
inline bool inDrawRange(const int* eye,int x,int y,int z) {
    if (!eye) return true;
    const double dx=double(x)-eye[0],dy=double(y)-eye[1],dz=double(z)-eye[2];
    constexpr double limit=120.*1024.;
    return dx*dx+dy*dy+dz*dz < limit*limit;
}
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
    return std::fabs(q.u)>b.width-122 && std::fabs(q.u)<b.door+(oid==140?310:530) &&
           std::fabs(q.v-b.seat)<(trafficModel(oid)?810.f:535.f);
}
// A driver slows to a halt beside a stationary pedestrian. Crossings in
// front of the bumper remain collision tests. A missed offer expires.
inline int yieldSpeed(Pose car,int model,Pose p,int speed,int& timer,bool available){
    if (timer<0) { ++timer; return speed; }
    const auto box=spec(model);
    auto local=relative(car,p.x,p.z);
    const float lane=std::fabs(local.u);
    const float ahead=local.v-box.seat;
    if (!available || lane<box.width+85 || lane>box.door+430 ||
        std::fabs(car.y-p.y)>160 || ahead>900 || ahead<-320) {
        timer=0;
        return speed;
    }
    if (ahead>54) return int(std::ceil(std::fmin(float(speed),std::sqrt(10.f*(ahead-50)))));
    if (++timer>135) {timer=-48;return speed;}
    return 0;
}
// Traffic runs at 30 Hz. Keep driver intent separate from the distance
// actually travelled (a short last step at a waypoint is not a stop).
struct RoadMotion {
    int speed=0, courtesy=0;
    int advance(Pose car,int model,Pose player,int cruise,int leadGap,int& timer,bool onFoot,bool canOffer) {
        const Spec box=spec(model);
        const Local q=relative(car,player.x,player.z);
        const float side=std::fabs(q.u);
        const bool nearby=onFoot && std::fabs(car.y-player.y)<420.f;
        const float bumper=q.v-box.front;
        int target=cruise;
        // Brake for a person ahead. A sudden incursion inside the stopping
        // distance still reaches the swept collision solver.
        const bool front=nearby && side<=box.width+165 && q.v>0 && bumper<2800;
        if(front) {
            const float room=std::fmax(0.f,bumper-345.f);
            target=int(std::fmin(float(target),std::sqrt(12.f*room)));
            if(room<50 && speed<=24) courtesy=120;
        }
        // Keep the car still while she rounds the bonnet. The usual
        // side offer can then hold it while she reaches the handle.
        if(courtesy>0) {
            --courtesy;
            if(nearby && side<box.door+675 && q.v>=box.seat-850 && bumper<=720)target=0;
            else courtesy=0;
        }
        if(leadGap>=0)target=int(std::fmin(float(target),std::sqrt(12.f*std::fmax(0.f,leadGap-320.f))));
        const int offer=yieldSpeed(car,model,player,cruise,timer,canOffer && !front);
        // Lateral offers start late, so match the stopping point at the
        // door. Frontal braking always retains the finite stopping distance.
        speed=speed<target ? (speed+4<target?speed+4:target) : (speed-9>target?speed-9:target);
        if(offer<speed)speed=offer;
        return speed;
    }
    void stop(){speed=0;}
};

// The chassis can steer only while its tyres roll. The lane already
// contains the sampled corner arc, so follow its chord and limit yaw by
// distance, including short final steps. Commit only after collision checks.
inline int16_t rollingYaw(int16_t from,int16_t want,float travel) {
    const int delta=int16_t(want-from);
    const int limit=int(std::fmin(1000.f,travel*7.5f));
    return int16_t(from+(delta>limit?limit:delta<-limit?-limit:delta));
}
inline int leadDistance(Pose car,int model,Pose lead,int other) {
    if(std::fabs(car.y-lead.y)>420 || std::fabs(car.x-lead.x)>6200 || std::fabs(car.z-lead.z)>6200)return -1;
    const Local q=relative(car,lead.x,lead.z);
    const Spec a=spec(model),b=spec(other);
    if(q.v<=0 || std::fabs(q.u)>a.width+b.width+75 || std::cos(car.yaw-lead.yaw)<.45f)return -1;
    return int(std::fmax(0.f,q.v-a.front-b.rear));
}
// Reassign only behind the eye, with an extra margin for long buses.
// Keep both ends behind the same plane, even on an interpolated frame.
struct RoadView {
    float x,z,dx,dz;
    bool hidden(float px,float pz) const {
        const float len=std::hypot(dx,dz);
        return len>=1 && (px-x)*dx+(pz-z)*dz < -2800.f*len;
    }
};
inline int roadDemand(float distance) {
    return distance<13500 ? 4 : distance<24576 ? 3 : 1;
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
    const float mass=model==118?.38f:model==182?.68f:model==138?1.28f:1.f;
    return int(std::fmin(100.f,std::round((4.f+.19f*speed+.0037f*speed*speed)*mass)));
}
// Resolve only closing contacts. A passing wing mirror and a parked car are harmless.
// Long vehicles are represented by their actual bumper positions, even in reverse.
inline int injury(float closing,int model,bool cabin) {
    if (closing < 27.f) return 0;
    const float mass = model == 138 ? 1.25f : 1.f;
    const float v = closing - 24.f;
    return int(std::round(std::fmin(470.f, (12.f + .78f*v + .010f*v*v)*mass*(cabin ? .46f : 1.f))));
}
struct Ride {
    Pose pose;
    float speed;
    int model;
};
// The motion solver sweeps round probes just inside the body. Keep stopped
// traffic outside those probes so a side impact cannot pin the driver.
constexpr float probeRadius=70, sillInset=10, endInset=20;
inline Spec rideBounds(int model) {
    Spec b=spec(model);
    const bool bike=model==182 || model==118;
    b.width=(bike?135.f:b.width-sillInset)+probeRadius;
    b.front=(bike?b.front-13.f:b.front-endInset)+probeRadius;
    b.rear=(bike?b.rear-13.f:b.rear-endInset)+probeRadius;
    return b;
}
inline bool overlap(Pose a,Spec body,Pose b,Spec other) {
    if (std::fabs(a.y-b.y)>420 || std::fabs(a.x-b.x)>3400 || std::fabs(a.z-b.z)>3400) return false;
    auto axes=[](Pose p,Spec box,Pose q,Spec obj) {
        const float cs=std::cos(q.yaw-p.yaw), sn=std::sin(q.yaw-p.yaw);
        Local c=relative(p,q.x,q.z);
        const float length=.5f*(obj.front+obj.rear), offset=.5f*(obj.front-obj.rear);
        const float w=std::fabs(cs)*obj.width+std::fabs(sn)*length;
        const float d=std::fabs(sn)*obj.width+std::fabs(cs)*length;
        return std::fabs(c.u+sn*offset)<=box.width+w &&
               c.v+cs*offset<=box.front+d && c.v+cs*offset>=-box.rear-d;
    };
    return axes(a,body,b,other) && axes(b,other,a,body);
}
inline bool bumper(Pose a,Pose b,int model,Pose person,Contact& hit,float threshold=27.f) {
    if (!swept(a,b,model,person.x,person.y,person.z,hit)) return false;
    const Spec box=spec(model);
    const auto before=relative(a,person.x,person.z), after=relative(b,person.x,person.z);
    const float distance=gap(box,before);
    if (distance < 1 || gap(box,after)>145) return false;
    const float du=before.u-std::fmin(box.width,std::fmax(-box.width,before.u));
    const float dv=before.v-std::fmin(box.front,std::fmax(-box.rear,before.v));
    const float normal=(du*(before.u-after.u)+dv*(before.v-after.v))/distance;
    hit.speed=std::fmin(hit.speed,normal);
    return hit.speed>=threshold;
}
struct Impact {
    int grace=0, shift=0;
    float dx=0,dz=0;
    bool begin(int loss) {
        if (!loss || grace) return false;
        grace=32;
        return true;
    }
    void impulse(Contact hit) {
        shift=13;
        // Split the impulse between forward travel and clearing the nearer wing.
        const float v=std::fmin(hit.speed,134.f);
        dx=v*(.52f*hit.vx+.76f*hit.side*hit.vz);
        dz=v*(.52f*hit.vz-.76f*hit.side*hit.vx);
    }
};
struct Bone {int16_t parent,x,y,z;};
struct Rig {
    uint16_t n;
    uint8_t joint[14];
    Bone bones[27];
};
struct Slot {uint16_t oid,anim;};
constexpr int handoverTicks=38;
// The driver sits on the right. Let the rider step back while the driver
// pivots towards the front wing. The same door stays open for boarding.
inline float ramp(float t,float a,float b) {
    const float v=std::fmax(0.f,std::fmin(1.f,(t-a)/(b-a)));
    return v*v*(3-2*v);
}
struct Exchange {
    float driverDoor, riderBack, riderOut;
};
// Reach the latch before the occupant moves. Retain motion up to the
// open-door key while the two actors clear one another.
inline int exchange_frame(int tick,int lead,int full) {
    const float t=float(tick);
    const float phase=.78f*ramp(t,0,13)+.22f*ramp(t,13,38);
    return lead+int(std::lround((full-lead)*phase));
}
inline Exchange exchange(int tick,int side) {
    const float t=float(tick);
    const float give=ramp(t,4,15)*(1-ramp(t,25,38));
    return {ramp(t,2,11)*(side>0?1.f:1-ramp(t,27,38)),
            side>0?340*give:0.f, side>0?82*give:0.f};
}
inline bool approachDoor(float u,float v,float width,float seat,float speed,bool occupied=false) {
    return std::fabs(speed)<=(occupied?30:18) && std::fabs(u)>=width-80 &&
           std::fabs(u)<=width+(occupied?900:650) && std::fabs(v-seat)<=(occupied?810:540);
}
constexpr int firstDriver=241, driverCount=8, capacity=firstDriver+driverCount;
inline bool driver(int item) { return item>=firstDriver && item<capacity; }
struct Driver {
    int idle, car;             // zero until assigned to a nearby vehicle
    bool outside;
};
struct State {
    uint32_t cabinBytes;
    Driver drivers[driverCount];
    bool occupied, modernTransfer, paired;
    int passenger, transfer, doorSide;
    float door, driverDoor;
    int yield[240];
    bool ready, sparring;
    int active,model,offer,blocked,partner;
    float drag;
    Impact impact;
    Ride rider;
    bool pedestrian[capacity];
    bool touching[240];
    bool parked[240];
    int wait[240];
    Slot slots[capacity];
    Rig rigs[190];
};
inline State& state(){static State s{};return s;}
inline void reset(){
    auto& s=state();
    std::memset(&s,0,sizeof(s));
    s.active=s.partner=-1;
}
inline bool owned(int i){
    auto& s=state();
    return s.ready&&fleet(i)&&(s.active==i||s.parked[i]);
}
inline bool person(int i){return state().ready&&i>=0&&i<capacity&&state().slots[i].anim!=0;}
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
    // Older traffic builds end here. An optional trailer declares the eleven private Home clips.
    uint16_t first=0,clips=0;
    s.sparring=get(magic,4)&&!std::memcmp(magic,"SPR1",4)&&get(&first,2)&&get(&clips,2)&&
               first==1396&&clips==11;
    // CAB2 follows SPR1 only in the build with opening doors. The old format still works.
    if (s.sparring && get(magic,4)) {
        if (std::memcmp(magic,"CAB2",4) || !get(&s.cabinBytes,4) || !s.cabinBytes) return false;
        for (int k=0;k<driverCount;++k) {
            uint16_t row[4];
            if (!get(row,sizeof(row)) || row[0]!=firstDriver+k || (row[1]!=7 && row[1]!=148) ||
                row[2]!=1410+k || row[3]>=1210 || s.rigs[row[1]].n!=15) return false;
            s.slots[row[0]]={row[1],row[2]};
            s.drivers[k].idle=row[3];
        }
    }
    return true;
}
inline int occupant(int car) {
    if (!fleet(car)) return -1;
    for (int k=0;k<driverCount;++k)
        if (state().drivers[k].car==car && !state().drivers[k].outside) return firstDriver+k;
    return -1;
}
inline void doorsShut() {
    auto& s=state();
    s.occupied=s.modernTransfer=s.paired=false;
    s.door=s.driverDoor=0;
    s.passenger=s.transfer=s.doorSide=0;
    s.rider={};
}
} // street
void street_crash(uint8_t* lara,float speed,bool cabin,int model);
void street_contact(int item,int model,street::Pose before,street::Pose after,bool player);
}
