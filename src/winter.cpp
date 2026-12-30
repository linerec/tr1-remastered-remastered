// JOY winter. Only the top skin of exposed hard ground glazes over.
#include "winter.h"
#include "year.h"
#include "lara_moves.h"
#include "stride_core.h"
#include "city_physics.h"

namespace trmod { namespace winter {
bool ice(float x,float y,float z,int matter,bool exposed,bool wet) {
    if (toys::frozen(x,y,z)) return true;
    if (!exposed || !(matter==cityphys::ASPHALT || matter==cityphys::COBBLES ||
                      matter==cityphys::STONE || matter==cityphys::BRICK)) return false;
    const auto a=year::now();
    return (wet || a.cover>.24f) && a.warm<=0;
}
void skate(float x,float y,float z,const stride::State& s) {
    if (!s.v) return;
    moves::Want w;
    w.yaw=s.glide.face;
    w.body[0]=x; w.body[1]=y-382; w.body[2]=z;
    const float yaw=std::atan2(s.x,s.z);
    if (s.stopping) {
        w.move=moves::IceStop;
        w.phase=1-float(s.stopping)/s.duration;
    } else if (s.glide.shake>.04f) w.move=moves::IceWobble;
    else if (std::fabs(std::remainder(w.yaw-yaw,6.2831853f))>1.12f) w.move=moves::IceSpin;
    else w.move=s.glide.strides?moves::IceStride:moves::IceGlide;
    if (moves::available(w.move)) moves::want(w);
}
} }

#include "city_gl.h"
#include "city_data.h"
#include "city_sound.h"
#include "posture_play.h"
#include "game_tr1.h"
#include <mutex>

namespace trmod { namespace winter {
namespace {
struct Cap { float x,y,z,u,v,half; };
struct Fall { Flake bit{}; float vx=0,vy=0,vz=0; };
struct Snow {
    Cap teeth[24]{};
    int broken[24]{}, count=0, day=-1, cursor=0, wait=0;
    Fall fall[24]{};
    float x=0,z=0;
} snowpack;
std::mutex lock;
View picture;
void shed(const Cap& c,int kind,float side) {
    auto& a=snowpack;
    auto& f=a.fall[a.cursor++%24];
    f.bit={{c.x,c.y,c.z},std::atan2(c.v,c.u),kind,1};
    f.vx=c.v*side; f.vz=-c.u*side; f.vy=kind==1?-4.f:5.f;
    citysound::play(kind==1?"hit_glass":"hit_bags",f.bit.p,.65f,1.27f);
}
}
View view() {
    const std::lock_guard<std::mutex> held(lock);
    return picture;
}
bool strike(float ax,float ay,float az,float bx,float by,float bz) {
    auto& a=snowpack;
    const float x=bx-ax,y=by-ay,z=bz-az;
    bool hit=false;
    for (int i=0;i<a.count;++i) if (!a.broken[i]) {
        const Cap& c=a.teeth[i];
        const float t=std::clamp(((c.x-ax)*x+(c.y-128-ay)*y+(c.z-az)*z)/std::fmax(1.f,x*x+y*y+z*z),0.f,1.f);
        if (std::hypot(c.x-ax-t*x,c.z-az-t*z)>119 || std::fabs(c.y-128-ay-t*y)>167) continue;
        a.broken[i]=900;
        shed(c,1,0);
        hit=true;
    }
    return hit;
}
void step(uint8_t* it) {
    auto& a=snowpack;
    const auto* file=city::file();
    if (!file || year::cover(year::today(),year::hour())<=.18f) {
        if (a.day>=0) {
            a=Snow{};
            const std::lock_guard<std::mutex> held(lock);
            picture=View{};
        }
        return;
    }
    const int day=year::today();
    size_t n=0;
    const auto* cap=file->get<Cap>("WINR",n);
    if (!cap) return;
    const auto pos=[&](int off){ return float(*reinterpret_cast<int32_t*>(it+off)); };
    const float x=pos(tr1::ITEM_POS_X)-city::kX*1024,y=2560-pos(tr1::ITEM_POS_Y),z=pos(tr1::ITEM_POS_Z)-city::kZ*1024;
    if (a.day!=day) {
        a=Snow{}; a.day=day;
        for (size_t i=0;i<n && a.count<24;++i) if (cap[i].half<0) a.teeth[a.count++]=cap[i];
    }
    const float speed=std::hypot(x-a.x,z-a.z);
    a.x=x; a.z=z;
    if (a.wait) --a.wait;
    if (!a.wait && speed>=33 && speed<160 && y>1700) {
        for (size_t i=0;i<n;++i) {
            const Cap& c=cap[i];
            if (c.half<0 || std::fabs(y-c.y)>145) continue;
            const float along=(x-c.x)*c.u+(z-c.z)*c.v;
            const float side=(x-c.x)*c.v-(z-c.z)*c.u;
            if (std::fabs(along)>c.half || std::fabs(side)>218) continue;
            const float sign=side<0?1.f:-1.f;
            Cap q=c;
            q.x+=along*c.u+sign*150*c.v; q.z+=along*c.v-sign*150*c.u;
            shed(q,2,sign*54);
            a.wait=18;
            break;
        }
    }
    posture::Joint joints[15];
    if (std::fabs(z-397.5f*1024)<2000 && posture::read(it,joints)) {
        for (int j:{10,13}) {
            const auto hand=joints[j].p;
            strike(x+hand.x,y-hand.y,z+hand.z,x+hand.x,y-hand.y,z+hand.z);
        }
    }
    View v{};
    for (int i=0;i<a.count;++i) {
        const Cap& c=a.teeth[i];
        if (a.broken[i]) { --a.broken[i]; continue; }
        v.parts[v.count++]={{c.x,c.y,c.z},std::atan2(c.v,c.u),1,0};
    }
    for (auto& f:a.fall) {
        auto& b=f.bit;
        if (!b.age) continue;
        b.p[0]+=f.vx; b.p[1]+=f.vy; b.p[2]+=f.vz;
        f.vy-=b.kind==1?5.f:1.8f;
        if (++b.age>(b.kind==1?16:32) || b.p[1]<cityphys::ground(b.p[0],b.p[1]+90,b.p[2])) b.age=0;
        else v.parts[v.count++]=b;
    }
    const std::lock_guard<std::mutex> held(lock);
    picture=v;
}
} }
