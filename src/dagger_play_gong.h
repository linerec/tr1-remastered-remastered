#pragma once
#include "dagger_play.h"

namespace trmod { namespace silk {
// A single struck brass plate. Pairs of close modes beat as the rim dies away.
inline void ring(int16_t* out,size_t frames,float gain) {
    struct Mode { float Hz,seconds,weight,a=0,b=0,u=0,v=0; };
    static Mode rim[]={{193,.56f,.48f},{196.1f,.62f,.32f},{311,.37f,.27f},{448,.42f,.17f},
        {452,.48f,.16f},{781,.21f,.13f},{1083,.081f,.11f},{1819,.047f,.079f}};
    static unsigned seen=0;
    static int age=150000;
    const unsigned hit=gong.load(std::memory_order_relaxed);
    if(gain<=0) { seen=hit; age=150000; return; }
    if(hit!=seen) {
        seen=hit; age=0;
        for(auto& m:rim) {
            const float decay=std::exp(-1.f/(44100*m.seconds)),w=6.2831853f*m.Hz/44100;
            m.u=std::cos(w)*decay; m.v=std::sin(w)*decay;
            m.a+=m.weight;
        }
    }
    for(size_t i=0;i<frames && age<150000;++i,++age) {
        float s=0;
        for(auto& m:rim) {
            float right=m.a*m.u-m.b*m.v;
            m.b=m.b*m.u+m.a*m.v; m.a=right;
            s+=m.b;
        }
        s*=4100.f*gain*(std::min)(1.f,age*.008f);
        for(int j=0;j<2;++j) out[2*i+j]=int16_t(std::clamp(out[2*i+j]+s*(j?.83f:1.f),-32767.f,32767.f));
    }
}
} }
