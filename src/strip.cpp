#include "strip.h"

namespace trmod { namespace strip {
Sound Night::step(const Input& in) {
    if(!active) return Quiet;
    constexpr float dt=1.f/30;
    time+=dt;
    face=in.facing; her=in.feet;
    stroke=std::max(0.f,stroke-dt);
    travel=std::max(0.f,travel-dt);
    setting=std::max(0.f,setting-dt);
    // The orbit opens into a final leg from the north. A torch held skywards draws her onto that leg.
    if(in.torch && in.ray.y>.36f) answer=9;
    answer=std::max(0.f,answer-dt);
    float course=end() || answer>0 ? .22f*sinf(time*.63f) : remainderf(time*.225f,2*pi);
    bearing+=std::clamp(remainderf(course-bearing,2*pi),-.04f,.04f);
    bool act=in.act && !ready;
    for(int i=0;i<5;++i) {
        auto& b=sheep[i];
        V3 p=local(V3{b.x*1024/m,0,b.z*1024/m});
        if(b.doing==country::Lies) {
            const V3 d=p+V3{0,her.y+.45f,0}-in.bulb;
            bool shine=in.torch && kit::dot(kit::unit(d),in.ray)>.89f && kit::length(d)<16;
            const bool close=gap(her,p)<2.3f;
            if(i==4 ? !(act && close) : !shine && !close) continue;
            if(close) act=false;
            b.doing=country::Walks;
        }
        if(b.doing==country::Walks) {
            b.yaw=yaw+(i%2?pi/2:-pi/2);
            b.go=std::min(1.f,b.go+dt*4);
            const float stride=dt*2.4f*b.go;
            b.walked+=stride;
            b.x+=stride*sinf(b.yaw)*m/1024; b.z+=stride*cosf(b.yaw)*m/1024;
            if(fabsf(p.x)>11.8f) { b.doing=country::Looks; b.go=0; }
        }
    }
    int lid=-1;
    for(int i=0;i<16;++i) if(gap(her,box(i))<.56f) lid=i;
    Sound sound=lid>=0 && last!=lid?Ring:Quiet;
    last=lid;
    if(ready) return sound;
    const V3 forward{sinf(face),0,cosf(face)};
    if(pushing) {
        if(gap(her,trolley)>3 || fabsf(her.x)>30 || her.z<0 || her.z>228) {
            pushing=false;
            return sound;
        }
        V3 to=her+forward*.94f;
        if(!walls(to)) {
            if(gap(to,trolley)>.015f) travel=.14f;
            trolley=to; aim=face;
        }
        if(act) pushing=false;
    } else if(act) {
        if(gap(her,crates)<2 && held<2 && lit+held<16) {
            held=std::min(2,16-lit);
            return Set;
        }
        if(held) {
            V3 at=her+forward*.53f;
            int id=-1;
            for(int i=0;i<16;++i) if(gap(at,box(i))<1.35f) {
                bool free=true;
                for(int j=0;j<lit;++j) if(lamp[j].lid==i) free=false;
                if(free) { at=box(i); id=i; }
            }
            lamp[lit++]={at,id}; --held; setting=.90f;
            return Set;
        }
        if(gap(her,crank)<1.75f && turns<3) {
            if(stroke>.38f) return Quiet;
            setting=0;
            stroke=.63f;
            return ++turns==3?Cough:Swing;
        }
        if(gap(her,trolley)<1.9f) {
            setting=0;
            if(!(aligned() && !in.walk && turns==3 && lit>=2 && cleared())) pushing=true;
        } else {
            for(int i=0;i<lit;++i) if(gap(her,lamp[i].at)<1.45f) {
                lamp[i]=lamp[--lit]; held=1; setting=0;
                return Set;
            }
        }
    }
    if(act && !pushing && gap(her,trolley)<2 && aligned() && turns==3 && lit>=2 && cleared()) ready=true;
    return sound;
}
} }
