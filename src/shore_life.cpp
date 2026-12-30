#include "shore_life.h"
#include "city_data.h"
#include "street_day.h"
#include "tide.h"
#include <mutex>
#include <cstring>

namespace trmod::shore {
namespace {
using namespace highstreet;
enum Zone { Sand,Shingle,Pool,Rock,Wrack,Waterline };
struct Kind {
    const char* name;
    Zone zone;
    float low,high,number,reach,hide,place;
    int from=0,to=364;
    float dawn=0,dusk=24;
};
// Heights over spring low water. Density per square metre or flock size.
// A winter interval crosses New Year.
constexpr Kind kinds[]={
    {"cast",Sand,.55f,1.42f,7,3.3f,0,0},
    {"cockle",Shingle,.33f,1.66f,1.2f,4,0,0},
    {"razor",Shingle,.08f,.86f,.3f,5,0,0},
    {"mason",Sand,.02f,.8f,1.4f,3,0,0},
    {"tellin",Shingle,.12f,1.01f,.9f,3,0,0},
    {"purse",Shingle,.3f,1.92f,.07f,7,0,0},
    {"stone",Pool,0,2.5f,.49f,11,0,0},
    {"wrack",Wrack,0,2.5f,.84f,10,0,0},
    {"crab",Pool,0,2.5f,.78f,5,1.5f,0},
    {"hermit",Pool,0,2.5f,.48f,4,.75f,0},
    {"prawn",Pool,0,2.5f,3,4,1,0},
    {"goby",Pool,0,2.5f,1.25f,5,1,0},
    {"star",Pool,0,2.5f,.37f,5,0,0},
    {"beadlet",Rock,0,2.5f,2,4,0,0},
    {"limpet",Rock,0,2.5f,2,4,0,0},
    {"whelk",Rock,0,2.5f,.9f,4,0,0},
    {"barnacle",Rock,0,2.5f,3,3,0,0},
    {"mussel",Rock,0,2.5f,2,4,0,0},
    {"oysterbird",Waterline,0,2.2f,6,74,6,21,0,364,5,21},
    {"sanderling",Waterline,0,2.1f,9,48,4,30,243,119,6,19},
    {"dunlin",Waterline,0,2,21,77,6,38,0,364,5,21},
    {"turnstone",Waterline,0,2,5,49,4,53,0,364,5,21},
    {"redshank",Waterline,0,2,4,59,5,60,0,364,5,21},
    {"curlew",Waterline,0,.76f,3,100,11,70,0,364,5,21},
    {"gull",Waterline,0,2.4f,7,75,4,94,0,364,5,21},
    {"heron",Waterline,0,2,1,90,9,52,0,364,5,22},
    {"brent",Waterline,0,2,8,96,8,100,273,89,6,18}
};
std::vector<Group> groups;
struct State {
    Flight flight[std::size(kinds)];
    float last=0,flip=-10;
    Find turned;
    int day=-1;
} state;
struct Message {
    std::mutex lock;
    Find offer,turn;
    Visitor dogs[16];
    int count=0;
    float x=0,z=0,dx=0,dz=0;
    bool ride=false;
} msg;
unsigned hash(unsigned n) {
    n^=n>>16; n*=0x7feb352dU; n^=n>>15; n*=0x846ca68bU; return n^(n>>16);
}
float randomAt(unsigned n) { return (hash(n)&65535)/65536.f; }
Group* group(const char* name) {
    for(auto& g:groups) if(!std::strcmp(name,g.row.name)) return &g;
    return nullptr;
}
float dist(Visitor p,float x,float z) { return std::hypot(p.x-x,p.z-z)/M; }
float level(const View& v,float x,float z) { return -2560+v.sea*M*tide::share(x/B,z/B); }
bool active(const Kind& k,const View& v) {
    return v.hour>=k.dawn && v.hour<k.dusk && (k.from<=k.to ? v.day>=k.from && v.day<=k.to : v.day>=k.from || v.day<=k.to);
}
float edge(const flats::Bed& bed,const View& view,float z,float offset) {
    // Start offshore so a high bar hides the water behind it.
    float sea=level(view,0,z);
    for(int i=sand::Shore::width-2;i>0;--i) {
        float x=(1312+i)*256.f;
        float a=bed.shore.at(x,z);
        if(a<sea+offset) continue;
        float b=bed.shore.at(x+256,z);
        return x+256*clip((a-sea-offset)/std::max(.01f,a-b));
    }
    return 0;
}
void birds(const flats::Bed& bed,const View& view,const Kind& k,Flight& f,Group& g) {
    float t=view.time;
    const bool wading=!std::strcmp(k.name,"heron"),run=!std::strcmp(k.name,"sanderling");
    const bool gull=!std::strcmp(k.name,"gull");
    auto at=[&](bool other) {
        float z=(k.place+(other ? 3.37f : 0))*B;
        float x=edge(bed,view,z,gull ? 72.f : 12.f);
        if(wading) for(int j=0;j<133;j++) if(bed.pool(x-j*256,z)>20) { x-=j*256; break; }
        return V3{x,bed.shore.at(x,z),z};
    };
    if(std::abs(view.eye.z-k.place*B)>(k.reach+24)*M) return;
    V3 p=at(f.other);
    if(!p.x || dist(view.eye,p.x,p.z)>k.reach+15) return;
    float margin=k.hide+.74f*std::sqrt(k.number-1);
    bool danger=dist(view.her,p.x,p.z)<margin;
    for(int i=0;i<view.count;i++) danger|=dist(view.dogs[i],p.x,p.z)<margin+1;
    f.startle(t,danger);
    V3 a=at(!f.other),b=at(f.other);
    for(int i=0;i<int(k.number);i++) {
        float seed=13.64f*i+k.place;
        float u=clip((t-float(f.start)-.088f*(1+sinf(seed)))/5.9f);
        float air=spread(u),r=.74f*std::sqrt(float(i))*M;
        V3 q=circuit(a,b,u,seed);
        q.z+=r*std::cos(seed*2.19f);
        float pace=run ? 1.46f*std::sin(t*1.25f+seed*.013f) : .33f*std::sin(t*.81f+seed);
        float target=wading ? q.x : edge(bed,view,q.z,gull ? 72.f : 13.f);
        if(!target) continue;
        q.x+=(1-air)*(target-q.x+pace*M-r*(.4f+.5f*std::sin(seed)));
        float sea=level(view,q.x,q.z),land=bed.shore.at(q.x,q.z);
        if(air<.01f && !wading && land<sea-19) {
            q.x=edge(bed,view,q.z,8);
            land=bed.shore.at(q.x,q.z);
        }
        if(dist(view.eye,q.x,q.z)>k.reach || (!air && (land+2560)/M+1.95f>k.high)) continue;
        q.y=std::max(land,q.y*air+land*(1-air));
        float yaw=air>.01f ? bearing(circuit(a,b,std::min(1.f,u+.003f),seed)-circuit(a,b,u,seed)) :
            run ? (cosf(t*1.25f)>0 ? pi/2 : -pi/2) : 1.4f+.88f*std::sin(seed+t*.46f);
        float step=gull ? t*24 : run ? t*19 : t*5;
        g.members.push_back({q.x,q.y,q.z,yaw,.94f+.1f*randomAt(i),step+seed,air,flap(u,t,seed,gull)});
    }
}
void bank(const flats::Bed& bed,const View& view,const Kind& k,Group& g,Find& offer,float& nearest) {
    const int r=int(k.reach+1);
    for(int i=int(view.eye.x/M)-r;i<=int(view.eye.x/M)+r;i++)
    for(int j=int(view.eye.z/M)-r;j<=int(view.eye.z/M)+r;j++) {
        unsigned seed=hash(unsigned(i)*17489u+unsigned(j)*337u+unsigned(&k-kinds)*4049u);
        float many=k.number;
        if(k.zone==Shingle) many*=.33f+3*bed.at(i*M,j*M).shell/255.f;
        if(k.zone==Sand && randomAt(seed+18)<.54f) continue;
        for(int n=0;n<int(many+randomAt(seed));n++) {
            unsigned id=hash(seed+31*n);
            float a=randomAt(id+2),x=(i+randomAt(id))*M,z=(j+randomAt(id+1))*M;
            if(dist(view.eye,x,z)>k.reach || z<5*B || z>114*B) continue;
            float y=bed.shore.at(x,z),h=(y+2560)/M+1.95f;
            if(h<k.low || h>k.high) continue;
            const auto& soil=bed.at(x,z);
            float depth=bed.pool(x,z),sea=level(view,x,z);
            bool stone=!std::strcmp(k.name,"stone");
            bool cover=stone || k.zone==Wrack;
            bool onRock=soil.rock>63;
            if(k.zone==Rock && !onRock && depth<21) continue;
            if(k.zone==Pool && depth<(cover ? 5 : 14)) continue;
            if(k.zone==Wrack && depth<6 && !onRock && soil.shell<99) continue;
            if((k.zone==Sand || k.zone==Shingle) && (depth>6 || onRock || y<sea-27)) continue;
            bool fish=!std::strcmp(k.name,"prawn") || !std::strcmp(k.name,"goby");
            float wet=clip(std::max(depth,sea-y)/36);
            float yaw=a*2*pi,t=view.time,move=wet,scale=.84f+.28f*randomAt(id+5);
            float range=dist(view.her,x,z);
            if(k.name[0]=='h' && k.zone==Pool) scale*=.61f;
            if(k.zone==Rock || k.zone==Pool) {
                auto crowded=[&](const char* name,float radius) {
                    for(auto& a_:group(name)->members) {
                        float dx=x-a_.x,dz=z-a_.z;
                        if(dx*dx+dz*dz<radius*radius) return true;
                    }
                    return false;
                };
                if(crowded("stone",stone ? 101.f : 64.f)) continue;
                if(k.zone==Rock && (crowded("prawn",38) || crowded("goby",38) || crowded("star",48))) continue;
            }
            if(cover && depth>5 && range<nearest && std::abs(view.her.y-y)<300 && sea<y+64) {
                offer={view.day,int(id&0x3fffffff)+20,x,y,z};
                nearest=range;
            }
            if(cover && state.turned.id==int(id&0x3fffffff)+20) {
                float dt=t-state.flip;
                if(dt<4) {
                    float u=ease(dt*2.8f)*ease((4-dt)*2.8f);
                    x+=u*97;
                    y=bed.shore.at(x,z)+44*sinf(u*pi);
                    yaw+=u*2.5f;
                    auto* visitor=group("crab");
                    if(visitor && dt<1.13f) {
                        float cx=x-u*97+ease((dt-.38f)*1.33f)*109;
                        visitor->members.push_back({cx,bed.shore.at(cx,z),z,bearing({view.her.x-cx,0,view.her.z-z}),1,1,0,0});
                    }
                }
            }
            if(k.hide>0) {
                float near=fish ? std::min(range,dist(view.her,x+view.sunX*M,z+view.sunZ*M)) : range;
                float flee=ease((k.hide-near)/(k.hide*.48f));
                float side=x>view.her.x ? 1.f : -1.f;
                if(flee>0 && fish) yaw=1.57f*side;
                float goal=x+side*flee*(fish ? 176 : 109);
                move=0;
                if(fish) {
                    if(depth<19) continue;
                    if(bed.pool(goal,z)>16) x=goal;
                    else if(bed.pool(2*x-goal,z)>16) { x=2*x-goal; yaw=-yaw; }
                    y=bed.shore.at(x,z)+8;
                } else if(flee>0) {
                    // Face across the escape line. Stay and show both
                    // pincers if the rock offers no cover on this side.
                    const Instance* target=nullptr;
                    float best=.79f;
                    for(const auto& leaf:group("wrack")->members) {
                        float d=std::hypot(leaf.x-x,leaf.z-z)/M;
                        if(d<best && dist(view.her,leaf.x,leaf.z)>range) { best=d; target=&leaf; }
                    }
                    if(target) {
                        if(flee>.995f) continue;
                        yaw=std::atan2(x-target->x,z-target->z)+pi*.5f;
                        x+=(target->x-x)*flee; z+=(target->z-z)*flee;
                        y=bed.shore.at(x,z);
                    } else {
                        yaw=std::atan2(view.her.x-x,view.her.z-z);
                        move=flee;
                    }
                }
            }
            if(k.zone==Sand && k.name[0]=='c') {
                float dt=phase(t+a*57,57);
                if(dt<.32f) group("drop")->members.push_back({x,y+M*dt*(1.6f-4.9f*dt),z+dt*50,0,1,0,0,0});
            }
            if((cover || k.zone==Shingle || k.zone==Rock) && y>=sea)
                flats::step(x,z,60,t);
            g.members.push_back({x,y,z,yaw,scale,move,0,0});
        }
    }
}
}

bool open(const city::File& file) {
    close();
    size_t count,n;
    auto rows=file.get<Row>("SROW",count);
    if(!rows || !file.get<float>("SHLF",n)) return false;
    for(size_t i=0;i<count;i++) {
        if(rows[i].name[15] || size_t(rows[i].first)+rows[i].count>n/4) return false;
        groups.push_back({rows[i],{}});
        groups.back().members.reserve(512);
    }
    for(auto& k:kinds) if(!group(k.name)) return false;
    for(auto& s:shells) if(!group(s.model)) return false;
    return group("drop") && group("dinghy");
}
void close() {
    state=State{};
    groups.clear();
    std::lock_guard<std::mutex> lock(msg.lock);
    msg.offer=msg.turn=Find{}; msg.count=0; msg.ride=false;
}
void dog(float x,float y,float z) {
    if(x<328*1024 || z>122*1024) return;
    std::lock_guard<std::mutex> lock(msg.lock);
    if(msg.count<16) msg.dogs[msg.count++]={x,y,z};
}
void spray(float x,float z,float dx,float dz) {
    std::lock_guard<std::mutex> lock(msg.lock);
    msg.x=x; msg.z=z; msg.dx=dx; msg.dz=dz; msg.ride=true;
}
Find closest() { std::lock_guard<std::mutex> lock(msg.lock); return msg.offer; }
void turn(Find f) { std::lock_guard<std::mutex> lock(msg.lock); msg.turn=f; }
const std::vector<Group>& gather(const flats::Bed& bed,View v) {
    for(auto& g:groups) g.members.clear();
    if(state.day!=v.day || v.time<state.last) state=State{};
    state.day=v.day; state.last=v.time;
    Find offer;
    float near=1.38f;
    {
        std::lock_guard<std::mutex> lock(msg.lock);
        v.count=msg.count;
        std::copy_n(msg.dogs,v.count,v.dogs);
        msg.count=0;
        if(msg.turn.id>=20) {state.turned=msg.turn; state.flip=v.time; msg.turn=Find{};}
        if(msg.ride) {
            float x=msg.x,z=msg.z,dx=msg.dx,dz=msg.dz,speed=std::hypot(dx,dz);
            msg.ride=false;
            float y=bed.shore.at(x,z),depth=std::max(bed.pool(x,z),level(v,x,z)-y);
            if(depth>3 && depth<190 && speed>15) for(int i=0;i<64;i++) {
                float t=phase(v.time+i*.037,.42f),q=(i&1 ? 1.f : -1.f)*t*1.45f*M/speed;
                group("drop")->members.push_back({x+dz*q-19*dx*t,y+depth+M*t*(2.08f-4.9f*t),
                    z-dx*q-19*dz*t,0,1+randomAt(i)*2,0,0,0});
            }
        }
    }
    for(auto& k:kinds) if(active(k,v)) {
        Group& g=*group(k.name);
        if(k.zone==Waterline) birds(bed,v,k,state.flight[&k-kinds],g);
        else bank(bed,v,k,g,offer,near);
    }
    // Each tide uncovers examples of one species. All twelve entries
    // stay in the account even when the same beach is visited next year.
    int today=(v.day*5+7)%12;
    if(!(kept.load()&(1u<<today))) {
        for(int j=0;j<72;j++) {
            int key=v.day*91+j;
            float z=(9+randomAt(key)*86)*B,x=(352+randomAt(key+350)*27)*B;
            if(dist(v.eye,x,z)>12) continue;
            float y=bed.shore.at(x,z);
            if(y<level(v,x,z)+6 || bed.pool(x,z)>5 || y>-2580) continue;
            group(shells[today].model)->members.push_back({x,y,z,randomAt(key+87)*pi,1.17f,0,0,0});
            flats::step(x,z,60,v.time);
            if(dist(v.her,x,z)<near && std::abs(v.her.y-y)<211) {
                near=dist(v.her,x,z); offer={v.day,today,x,y,z};
            }
        }
    }
    if(dist(v.eye,362*B,67*B)<86) {
        float x=362*B,z=67*B,y=bed.shore.at(x,z),water=level(v,x,z);
        group("dinghy")->members.push_back({x,std::max(y,water-94),z,.31f,1,clip((y-water+94)/94),0,0});
    }
    std::lock_guard<std::mutex> lock(msg.lock);
    msg.offer=offer;
    return groups;
}

bool position(Work& out,const Shift& row,float wall,int day,float hour,float time,float water,Floor floor) {
    if(hour<row.start || hour>=row.end || water>-.52f) return false;
    float z=row.v*B;
    float rate=tide::running(day,hour);
    float window=std::min(hour-row.start,row.end-hour);
    float travel=std::min(1.f,std::min(window*1.48f,(-water-.52f)*1.64f));
    bool net=row.job==Push,rider=row.job==Ride;
    if(rider) z+=M*6*std::sin(time*.19f);
    float x=wall+28*M;
    const float target=-2560+M*(water+(net ? -.32f : rider ? .04f : .12f)+std::max(0.f,rate)*.18f);
    while(x<wall+row.reach*M && floor(x,z)>target+12) x+=96;
    if(!net) x-=125;
    float goal=wall+M*16+(x-wall-M*16)*travel;
    float ground=floor(goal,z);
    if(ground<-2560+water*M-(net ? 186.f : 0.f)) return false;
    out={goal,z,rider ? (std::cos(time*.19f)>0 ? 0.f : pi) :
        travel<1 && (rate>0 || row.end-hour<.68f) ? -pi*.5f : pi*.5f,travel<1 || rider};
    return true;
}
const char* vertex=R"GLSL(
struct Point { vec3 xyz; uint code; };
layout(std430,binding=44) readonly buffer Models { Point points[]; };
layout(std430,binding=45) readonly buffer Instances { vec4 pose[]; };
layout(location=0) uniform vec4 kind;
layout(location=0) out vec3 relative;
layout(location=1) out vec3 ink;
void main() {
    Point point=points[gl_VertexID];
    vec4 base=pose[2*gl_InstanceID],m=pose[2*gl_InstanceID+1];
    uint rgb=point.code,part=rgb>>24;
    ink=vec3((rgb>>16)&255u,(rgb>>8)&255u,rgb&255u)/255.;
    vec3 p=point.xyz;
    if(part==1u) p.y+=max(0.,p.z-1.)*m.y*.76;
    if(part==6u) p*=mix(.09,1.,m.y);
    if(part==7u) {p.y+=length(p.xz)*m.y*.83;p.xz*=1.-.54*m.y;p.x+=p.y*.12*sin(F.cam.w*2.+base.z);}
    if(part==2u) {
        float peck=max(0.,sin(m.y*.52))*(1.-m.z);
        p.y-=.82*p.y*peck*smoothstep(1.,9.,p.z);
        p.z+=3.*peck;
    }
    if(part==3u || part==4u) {
        float step_=sin(m.y)*(part==3u ? 1. : -1.);
        p.z+=1.85*step_;p.y+=max(0.,step_)*1.65;
    }
    if(part==5u) {
        p.y+=abs(p.x)*sin(m.w)*m.z;
        p.x*=cos(m.w)*m.z;
        if(m.z<.01) p=vec3(0.);
    }
    if(kind.x>.5) {
        float a=.29*m.y;
        p.xy=mat2(cos(a),sin(a),-sin(a),cos(a))*p.xy;
        p.y+=6.*m.y;
    }
    float c=cos(base.w),s=sin(base.w);
    p.xz=mat2(c,-s,s,c)*p.xz;
    relative=base.xyz-F.cam.xyz+p*4.34*m.x;
    gl_Position=clip_pos(relative);
}
)GLSL";
const char* fragment=R"GLSL(
layout(location=0) in vec3 relative;
layout(location=1) in vec3 ink;
void main() {
    vec3 n=normalize(cross(dFdx(relative),dFdy(relative)));
    if(dot(n,relative)>0.) n=-n;
    result=vec4(beachLight(relative,n,ink*ink,0.,.13),1.);
}
)GLSL";
}
