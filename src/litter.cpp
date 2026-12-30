#include "litter.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <istream>
#include <mutex>
#include <string>

namespace trmod::litter {
constexpr int town=2048*2048, hill=1024*1024, side=1025;
static_assert(sizeof(Heap)==16 && sizeof(Kick)==48);
bool Atlas::read(FILE* f) {
    struct Head { char magic[8]; unsigned count,size; } h;
    if (!f || fread(&h,sizeof h,1,f)!=1 || memcmp(h.magic,"KMSLEAF1",8) ||
        h.count!=places || h.size!=tile || fread(heaps,sizeof heaps,1,f)!=1) return false;
    for (auto p:heaps) if (!(p.x>=0 && p.x<524288 && p.z>=0 && p.z<524288 &&
        fabsf(p.y)<40000 && p.height>=200 && p.height<500)) return false;
    auto take=[&](auto& v,int n) {
        v.resize(n);
        return fread(v.data(),4,n,f)==size_t(n);
    };
    if (!take(cells,town+hill) || !take(ground,2*side*side) || !take(art,6*tile*tile) || fgetc(f)!=EOF) return false;
    for (auto h_:ground) if (!(fabsf(h_)<2000000)) return false;
    return true;
}

bool Tracks::centre(float px,float pz) {
    int dx=int(floorf(px/pitch))-width/2-x, dz=int(floorf(pz/pitch))-width/2-z;
    if (abs(dx)<24 && abs(dz)<24) return false;
    x+=dx; z+=dz;
    if (abs(dx)>=width || abs(dz)>=width) memset(value,0,sizeof value);
    else for (int k=0;k<width;++k) {
        int i=dz>=0 ? k : width-1-k;
        if (i+dz<0 || i+dz>=width) memset(value[i],0,sizeof value[i]);
        else {
            memmove(value[i]+(dx<0 ? -dx : 0),value[i+dz]+(dx>0 ? dx : 0),(width-abs(dx))*sizeof(float));
            memset(value[i]+(dx>0 ? width-dx : 0),0,abs(dx)*sizeof(float));
        }
    }
    return true;
}
float Tracks::at(float px,float pz) const {
    int i=int(floorf(px/pitch))-x,j=int(floorf(pz/pitch))-z;
    return unsigned(i)<width && unsigned(j)<width ? value[j][i] : 0;
}
void Tracks::press(float px,float pz,float radius,float amount) {
    float a=px/pitch-x-.5f,b=pz/pitch-z-.5f,r=radius/pitch;
    for (int j=(std::max)(0,int(b-r)); j<=b+r && j<width; ++j)
        for (int i=(std::max)(0,int(a-r)); i<=a+r && i<width; ++i) {
            float weight=1-((i-a)*(i-a)+(j-b)*(j-b))/(r*r);
            if (weight>0) value[j][i]=std::clamp(value[j][i]+amount*weight,-1.f,1.f);
        }
}

static float unit(float v) { return std::clamp(v,0.f,1.f); }
Season season(int day,float snow,float force) {
    int d=(day%365+365)%365;
    bool pink=d>=97 && d<158;
    float many=pink ? unit((d-97)/17.f)*unit((158-d)/18.f) :
        d<32 ? .25f*unit((31-d)/31.f) : unit((d-265)/32.f)*(1-.75f*unit((d-328)/37.f));
    return {(force>=0 ? unit(force) : many)*unit(1-snow*2.2f),d<32 ? 1.f : unit((d-319)/24.f),pink};
}

std::atomic<bool> active{false};
namespace {
std::mutex guard;
Atlas data;
Tracks tracks;
Frame now={};
float forced=-1,focusX=0,focusZ=0,distance=0,windSound=0;
double clockAt=-1,nextGust=0;
int dayAt=-1;
unsigned sequence=0,footNo=0;
bool flying=false,dirty=true,windDue=false,hasPlayer=false;
Heap extra={},apple={},landing={};
int grace=0;
float broken[places]={};
float sq(float x) { return x*x; }
int closest(float x,float z,float radius,bool crew=false) {
    int result=-1;
    for (int i=0;i<=places;i++) {
        auto h=i==places ? extra : data.heaps[i];
        if (!h.height || (crew ? i==places : i<places && broken[i]>0)) continue;
        float d=sq(x-h.x)+sq(z-h.z);
        if (d<radius*radius) { radius=sqrtf(d); result=i; }
    }
    return result;
}
float height(float x,float z) {
    int i=int(x/512), j=int(z/512);
    if (unsigned(i)>=1024 || unsigned(j)>=2048 || x<0 || z<0) return -1e7f;
    float u=x/512-i,v=z/512-j;
    auto* p=data.ground.data()+(j/1024)*side*side+i*side+j%1024;
    return (p[0]*(1-u)+p[side]*u)*(1-v)+(p[1]*(1-u)+p[side+1]*u)*v;
}
unsigned cell(float x,float z) {
    if (x<0 || x>=524288 || z<0 || z>=1048576) return 0;
    return data.cells[z<524288 ? int(x/256)*2048+int(z/256) : town+int(x/512)*1024+int(z/512)-1024];
}
float amountAt(float x,float z) {
    float base=((cell(x,z)>>(now.pink ? 8 : 0))&255)/255.f;
    return unit(base*now.many+tracks.at(x,z));
}
void reset() {
    memset(tracks.value,0,sizeof tracks.value);
    memset(broken,0,sizeof broken);
    now.count=0; dirty=true; extra={}; flying=false; distance=0; hasPlayer=false;
    nextGust=windSound=0; windDue=false; grace=0; apple={};
}
// Twelve sectors. The vertex shader spreads the confetti about the same
// landing sites. On the last frame give their share back to the ground.
void settle(const Kick& k) {
    for (int j=0;j<12;++j) {
        float angle=j*.52359878f;
        float dx=k.dx+cosf(angle)*k.ring,dz=k.dz+sinf(angle)*k.ring;
        tracks.press(k.x+k.reach*dx,k.z+k.reach*dz,k.radius*.65f+44,
                     k.amount*(k.ring>.8f ? .32f : .085f));
    }
    dirty=true;
}
enum Cause { Shoe, Paw, Wheel, Roll, Run, Land, Burst, Wind };
float disturb(float x,float y,float z,float dx,float dz,Cause why,bool hers=false) {
    if (fabsf(y-height(x,z))>168 || fabsf(x-focusX)>12900 || fabsf(z-focusZ)>12900) return 0;
    int heap=now.pink || now.old>.65f || now.many<.42f ? -1 : closest(x,z,435);
    float a=amountAt(x,z);
    if (heap>=0 && (hers || why==Land)) {
        Heap h=heap==places ? extra : data.heaps[heap];
        if (heap==places) extra={}; else broken[heap]=1;
        if (why==Land && hers) { landing=h; grace=2; }
        if (heap<places && heap%3==1) apple=h;
        x=h.x; z=h.z; a=1; why=Burst;
    }
    if (a<.023f) return 0;
    bool ring=why==Land || why==Burst;
    float r=why==Burst ? 528.f : ring ? 238.f : why==Roll ? 176.f : why==Paw ? 62.f : why==Wind ? 186.f : 102.f;
    float lift=why==Burst ? 760.f : ring ? 410.f : why==Wind ? 298.f : why==Run ? 248.f : why==Roll ? 132.f : 74.f;
    float push=(.26f+.74f*(1-now.flat))*(.55f+.45f*a);
    float reach=(ring ? r*1.62f : why==Run ? 410.f : why==Wind ? 475.f : 165.f)*(.4f+.6f*push);
    float len=(std::max)(1.f,std::hypot(dx,dz));
    float removed=a*(why==Wind ? .24f : .98f);
    tracks.press(x,z,r,-removed*1.25f);
    dirty=true;
    if (now.count==events) {
        // Merge the oldest scatter into the ground first under heavy traffic.
        settle(now.kicks[0]);
        memmove(now.kicks,now.kicks+1,(events-1)*sizeof(Kick));
        --now.count;
    }
    now.kicks[now.count++]={x,z,0,.22f+sqrtf(lift*push)*.042f,
        ring ? 0.f : dx/len,ring ? 0.f : dz/len,reach,r,
        lift*push,ring ? 1.f : .39f,removed,float(++sequence%65536)};
    return why==Burst ? 2.f : a;
}
}

void open(Atlas& a) {
    std::lock_guard<std::mutex> lock(guard);
    data.cells.swap(a.cells); data.ground.swap(a.ground);
    memcpy(data.heaps,a.heaps,sizeof data.heaps);
    dayAt=-1; clockAt=-1; reset();
}
void close() {
    std::lock_guard<std::mutex> lock(guard);
    active=false; data={}; reset();
}
bool begin(int day,float snow,float wet,float frost) {
    std::lock_guard<std::mutex> lock(guard);
    auto s=season(day,snow,forced);
    buried=forced!=0 && snow>=.45f;
    if (s.many<=0 || data.cells.empty()) { active=false; return false; }
    if (dayAt!=day || !active) reset();
    dayAt=day; now.many=s.many; now.pink=s.pink ? 1.f : 0.f;
    now.old=s.old; now.flat=unit(wet*.83f+s.old*.86f); now.frost=unit(frost);
    active=true;
    return true;
}
void frame(float x,float z,double seconds,float wind,float dx,float dz,Frame& out,float* upload) {
    std::lock_guard<std::mutex> lock(guard);
    if (!active) { out={}; return; }
    if (seconds<clockAt) reset();
    float dt=clockAt<0 ? 0.f : float(seconds-clockAt);
    clockAt=seconds; now.time=float(fmod(seconds,3600.));
    if (!hasPlayer) { focusX=x; focusZ=z; }
    dirty|=tracks.centre(focusX,focusZ);
    int n=0;
    for (int i=0;i<now.count;i++) {
        Kick a=now.kicks[i]; a.age+=dt;
        if (a.age>=a.life) settle(a);
        else now.kicks[n++]=a;
    }
    now.count=n;
    if (wind>.32f && seconds>=nextGust && now.flat<.8f) {
        nextGust=seconds+1.45-.96*wind;
        for (int i=0;i<7;i++) {
            float t=now.time*3+i*2.4f;
            float px=x+cosf(t)*(540+i*452),pz=z+sinf(t)*(540+i*452);
            float swirl=((cell(px,pz)>>16)&255)/255.f;
            if (disturb(px,height(px,pz),pz,dx-sinf(t)*swirl,dz+cosf(t)*swirl,Wind)) {
                if (seconds>=windSound) { windDue=true; windSound=float(seconds)+3; }
                break;
            }
        }
    }
    now.heap={};
    int i=closest(x,z,15700);
    if (i>=0 && !now.pink && now.old<.65f && now.many>=.42f) {
        now.heap=i==places ? extra : data.heaps[i];
        now.heap.height*=now.many*(1-.39f*now.flat);
    }
    now.ox=tracks.x*pitch; now.oz=tracks.z*pitch;
    now.upload=dirty;
    if (dirty) memcpy(upload,tracks.value,sizeof tracks.value);
    dirty=false; out=now;
}
void wheel(float x,float y,float z,float vx,float vz,float half) {
    if (!active || vx*vx+vz*vz<9) return;
    std::lock_guard<std::mutex> lock(guard);
    if (!active || fabsf(x-focusX)>8000 || fabsf(z-focusZ)>8000) return;
    float speed=std::hypot(vx,vz);
    if (speed>680) return;
    float dx=vx/speed,dz=vz/speed;
    for (float k:{-half,half}) {
        for (float d=0;d<speed;d+=104) disturb(x+dz*k-d*dx,y,z-dx*k-d*dz,dx,dz,Wheel);
        if (!half) break;
    }
}
void step(float x,float y,float z,float yaw,bool dog,bool run) {
    if (!active) return;
    std::lock_guard<std::mutex> lock(guard);
    for (int i=0;i<now.count;i++) {
        const auto& k=now.kicks[i];
        if (k.age<.14f && sq(k.x-x)+sq(k.z-z)<sq(62)) return;
    }
    if (active) disturb(x,y,z,sinf(yaw),cosf(yaw),dog ? Paw : run ? Run : Shoe);
}
bool soft(float x,float y,float z) {
    if (!active) return false;
    std::lock_guard<std::mutex> lock(guard);
    bool caught=grace && sq(x-landing.x)+sq(z-landing.z)<sq(500);
    return active && !now.pink && now.many>=.42f && now.old<.65f && (caught || closest(x,z,435)>=0) && fabsf(y-height(x,z))<168;
}
void player(const float* p,float dx,float dz,float yaw,bool foot,bool air,bool slide,float wheels,
            bool (*sound)(const char*,const float*,float,float)) {
    if (!active) return;
    if (wheels>=0) wheel(p[0],p[1],p[2],dx,dz,wheels);
    const char* name=nullptr;
    bool wind=false;
    {
        std::lock_guard<std::mutex> lock(guard);
        if (!active) return;
        if (grace) --grace;
        hasPlayer=true; focusX=p[0]; focusZ=p[2];
        dirty|=tracks.centre(focusX,focusZ);
        float speed=std::hypot(dx,dz);
        bool land=flying && !air;
        flying=air && foot;
        distance=foot && !air ? distance+speed : 0.f;
        wind=windDue; windDue=false;
        if (foot && !air && (land || distance>=(slide ? 64.f : speed>35 ? 351.f : 247.f))) {
            float s=sinf(yaw),c=cosf(yaw),lateral=land || slide ? 0.f : (++footNo&1) ? 47.f : -47.f;
            float a=disturb(p[0]+lateral*c,p[1],p[2]-lateral*s,dx,dz,land ? Land : slide ? Roll : speed>35 ? Run : Shoe,true);
            distance=0;
            static const char* dry[]={"leaf_step_1","leaf_step_2","leaf_step_3","leaf_step_4","leaf_step_5","leaf_step_6"};
            static const char* wet[]={"leaf_wet_1","leaf_wet_2","leaf_wet_3","leaf_wet_4"};
            if (a>0) name=land || a>1 ? "leaf_burst" : now.flat>.55f ? wet[footNo%4] :
                a>.74f || speed>40 || slide ? "leaf_wade" : dry[footNo%6];
        }
    }
    if (sound && wind) sound("leaf_wind",p,.42f,1);
    if (sound && name) sound(name,p,slide ? .35f : .78f,1);
}
bool found(Heap& h) {
    if (!active) return false;
    std::lock_guard<std::mutex> lock(guard);
    h=apple; apple={};
    return h.height>0;
}
bool sweep(float x,float z,Heap& h) {
    if (!active) return false;
    std::lock_guard<std::mutex> lock(guard);
    int i=closest(x,z,13500,true);
    if (!active || i<0 || i==places || now.pink || now.old>.65f || now.many<.42f) return false;
    h=data.heaps[i]; return true;
}
void command(std::istream& in,char* answer,int size) {
    std::lock_guard<std::mutex> lock(guard);
    std::string word;
    in>>word;
    if (word=="amount") {
        std::string what; in>>what;
        char* end=nullptr;
        float a=std::strtof(what.c_str(),&end);
        if (what=="auto") forced=-1;
        else if (what=="off") forced=0;
        else if (!what.empty() && !*end && a>=0 && a<=1) forced=a;
        else word.clear();
    } else if (active && word=="heap") extra={focusX,height(focusX,focusZ),focusZ,355};
    else if (active && word=="kick") disturb(focusX,height(focusX,focusZ),focusZ,0,1,Land);
    else if (word!="state") word.clear();
    if (word.empty()) snprintf(answer,size,"leaves amount 0..1|off|auto, heap, kick, state (heap and kick need cover)");
    else snprintf(answer,size,"leaves %s day %d amount %.3f override %.2f petals %d at %.2f %.2f depth %.3f kicks %d",
        active ? "on" : "off",dayAt,now.many,forced,int(now.pink),focusX/1024,focusZ/1024,active ? amountAt(focusX,focusZ) : 0.f,now.count);
}
}
