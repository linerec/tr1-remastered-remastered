// The surveyed bay. Local +y up, +z from the pivot towards the chalk.
// Its western toe is at x149. Engine space has y down.
#pragma once
#include "hook_model.h"
namespace trmod { namespace door {
using kit::V3;
using kit::Mat;
constexpr V3 foot{150*1024,-19456,34*1024};
constexpr int pace=36*15/2;                 // GYM walk, stride.cpp, two plants per cycle
constexpr int outer=280, farPost=outer+13*pace;
constexpr int radius=112, back=28, jamb=back+2*pace, stop=jamb+radius, inner=stop+11*pace;
constexpr int throat=256, span=800, east=1024, entry=2780, exitPost=3530;
constexpr int centres[]={-612,-392,-164,0,164,392,612};
constexpr int brickX(int n){return -centres[n];} // she faces -z, her left is +x
constexpr int brickY(int n){return 460+(3-(n<3?3-n:n-3))*44;}
constexpr int sweep[]={3,2,4,1,5,0,6};     // from the crown, first left, then right
constexpr int socketX=-710, socketY=634;
struct Block { V3 a,b; };
constexpr Block fabric[]={
    {{-1024,-20,0},{-span,1860,4096}}, {{span,-20,0},{east,1860,entry}},
    {{span,-20,exitPost},{east,1860,4096}}, {{span,1060,entry},{east,1860,exitPost}},
    {{-span,-20,inner+radius},{span,1860,4096}}, {{-span,-20,0},{span,1860,back}},
    {{-span,-20,jamb-130},{-throat,1800,jamb}}, {{throat,-20,jamb-130},{span,1800,jamb}},
    {{-throat,960,jamb-130},{throat,1800,jamb}}, {{-span,1700,0},{span,1860,4096}}
};
constexpr Block bench{{535,0,1660},{790,402,2340}};
constexpr Block lunch{{162,0,96},{450,314,352}};
constexpr Block leaf{{0,0,-48},{2*throat,960,0}};
inline Mat hinge(float opening){
    return kit::move({-throat,0,jamb})*kit::ry(opening*(90*kit::kDeg));
}
inline V3 local(V3 p){return {p.x-foot.x,foot.y-p.y,p.z-foot.z};}
inline V3 world(V3 p){return {foot.x+p.x,foot.y-p.y,foot.z+p.z};}
inline bool closeBy(V3 p){return p.x>-1800 && p.x<3000 && p.z>-500 && p.z<4600 && p.y>-750 && p.y<2300;}
inline float clamp(float v,float a,float b){return v<a?a:v>b?b:v;}
inline float ceiling(float x){
    const float q=x/span;
    return 960+740*std::sqrt(clamp(1-q*q,0,1));
}
inline bool within(Block b,V3 p,float r){
    return p.x>b.a.x-r && p.x<b.b.x+r && p.z>b.a.z-r && p.z<b.b.z+r;
}
// Round shoulders around the jambs, flat-wall recovery for an old save in brick.
inline void solid(Block b,V3& p){
    if(p.y+762<=b.a.y || p.y>=b.b.y || !within(b,p,radius))return;
    const float dx=p.x-clamp(p.x,b.a.x,b.b.x),dz=p.z-clamp(p.z,b.a.z,b.b.z);
    const float d=std::sqrt(dx*dx+dz*dz);
    if(d>=radius)return;
    if(d>.001f){p.x+=dx*(radius/d-1);p.z+=dz*(radius/d-1);return;}
    const float a=p.x-b.a.x,c=b.b.x-p.x,e=p.z-b.a.z,f=b.b.z-p.z;
    if(a<c && a<e && a<f)p.x=b.a.x-radius;
    else if(c<e && c<f)p.x=b.b.x+radius;
    else p.z=e<f?b.a.z-radius:b.b.z+radius;
}
inline V3 inLeaf(V3 p,float angle){
    return kit::ry(-angle*(90*kit::kDeg)).turn(p-V3{-throat,0,jamb});
}
inline void collide(V3& p,float angle){
    if(!closeBy(p))return;
    // Old Home saves could stand anywhere on the slab. Recover towards
    // the gallery where the other side of a new wall is the ravine.
    if(p.y<960 && p.x>=-1024 && p.x<span && p.z>=0 && p.z<=4096){
        if(p.x< -span)p.x=-span+radius;
        if(p.z>inner+radius)p.z=inner;
        if(p.z<back || (angle==0 && p.z<jamb))p.z=stop;
        if(p.x>=bench.a.x && p.z>=bench.a.z && p.z<=bench.b.z)p.x=bench.a.x-radius;
    }
    for(int i=0;i<3;++i){
        for(auto b:fabric)solid(b,p);
        solid(bench,p);
        if(angle>0)solid(lunch,p);
        V3 q=inLeaf(p,angle);
        solid(leaf,q);p=hinge(angle)(q);
    }
}
inline bool opaque(V3 p,float angle){
    if(p.y<0)return true;
    for(auto b:fabric)if(p.y>b.a.y-30 && p.y<b.b.y+30 && within(b,p,32))return true;
    if(p.y<435 && within(bench,p,30))return true;
    if(angle>0 && p.y<420 && within(lunch,p,30))return true;
    if(p.y<990 && within(leaf,inLeaf(p,angle),30))return true;
    return p.z>0 && p.z<4096 && std::fabs(p.x)<span && p.y>ceiling(p.x)-45;
}
// Net distance along the course. Walking back over a joint cannot buy a pace.
struct Measure {
    V3 last{};
    int count=0;
    bool inside=false, on=false;
    void begin(V3 p,bool in){last=p;inside=in;on=true;count=0;}
    int advance(V3 p,bool walk,bool running,bool ground){
        if(!on)return 0;
        const V3 d=p-last;
        last=p;
        float length=inside?inner-p.z:p.z-outer;
        bool lane=inside?p.x>=-span && p.x<280:p.x>=east-75 && p.x<1990;
        if(!lane || !ground || running || length< -120 ||
           d.x*d.x+d.z*d.z>30*30 || (!walk && (std::fabs(d.z)>2 || std::fabs(d.x)>2))){
            on=false;
            return -1;
        }
        if(!walk || length<(count+1)*pace)return 0;
        if(++count==(inside?11:13))on=false;
        return count;
    }
};
inline int nearest(float x){
    int i=0;
    while(i<6 && -x>(centres[i]+centres[i+1])*.5f)++i;
    return i;
}
struct Sheet {
    int turn=1, dx=2, dz=-2;
    bool reverse=true, lamp=false;
    bool fits()const{return lamp && !turn && !dx && !dz && !reverse;}
};
inline bool operate(Sheet& a,int turn,int dx,int dz,bool flip,bool lamp){
    a.turn=(a.turn+turn+4)%4;
    a.dx=int(clamp(float(a.dx+dx),-4,4));
    a.dz=int(clamp(float(a.dz+dz),-4,4));
    a.reverse^=flip;
    a.lamp^=lamp;
    return a.fits();
}
constexpr int gate=256;             // gate.cpp, preserve orbit and consume movement
struct View {
    float angle=0, dust=0;
    int chalk=0, pressed=0, focus=-1;
    bool revealed=false, enabled=false, inspecting=false, seated=false, drawer=false, working=false, day=true;
    Sheet paper;
};
inline View& picture(){static View s;return s;}
inline std::mutex& latch(){static std::mutex m;return m;}
inline View read(){std::lock_guard<std::mutex> l(latch());return picture();}
inline void show(View s){std::lock_guard<std::mutex> l(latch());picture()=s;}
enum Part { Stone, Panel, Broom, Counter, Plate, Down, Point, Dust, Chalk, Meal, Glass, Drawer, Count };
kit::Mesh build(Part part);
constexpr int pixels=1024;
const uint32_t* image(Sheet s,bool together,bool solved);
Mat table();
const uint32_t* pencil();
enum Sound { ChalkSound, Dead, Hollow, Slide, Click, Latch, Fall, Grind, Last };
void strike(Sound what);
void mix(int16_t* stereo,int frames);
} }

namespace trmod { namespace door {
// Query a chase ray like other solid scenery. Never change its yaw or pitch.
inline void clearance(int& x,int& y,int& z,int tx,int ty,int tz){
    const V3 target=local({float(tx),float(ty),float(tz)});
    if(!closeBy(target))return;
    const View v=read();
    if(!v.enabled || opaque(target,v.angle))return;
    const V3 off{float(x-tx),float(ty-y),float(z-tz)};
    const float length=kit::length(off);
    if(length<32 || length>5000)return;
    const int n=1+int(length/26);
    for(int j=1;j<=n;++j){
        if(!opaque(target+off*(float(j)/n),v.angle))continue;
        const float t=(j-1.f)/n;
        const V3 eye=world(target+off*(t<.025f?.025f:t));
        x=int(std::round(eye.x));y=int(std::round(eye.y));z=int(std::round(eye.z));
        return;
    }
}
} }
