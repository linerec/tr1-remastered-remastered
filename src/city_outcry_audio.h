#pragma once
#include "city_outcry.h"
#include "city_mix.h"
#include <cstdio>
namespace trmod { namespace outcry_audio {
using namespace outcry;
// Offline sound tools also run without minds.
struct Feed {
    decltype(&recordings) choose;
    decltype(&sounding) live;
    decltype(&outcry::crowd) beds;
    decltype(&fight::shock) notice;
};
inline Feed feed{};
inline const citymix::Bank* loaded;
inline int table[Voices][Words+GetDown], crowds[5];
// The bank lives to the end of the session. Only its loader writes these.
inline void bind(const citymix::Bank& b) {
    loaded=&b;
    for(int i=0;i<Voices;++i) {
        char name[48];
        for(int k=0;k<Words;++k) {
            std::snprintf(name,sizeof name,"cry_%s_%s",voices[i],kinds[k]);
            table[i][k]=b.find(name);
        }
        for(int l=1;l<GetDown;++l) {
            std::snprintf(name,sizeof name,"cry_%s_l%02d",voices[i],l);
            table[i][Words+l]=b.find(name);
        }
    }
    const char* names[]={"crowd_panic_near","crowd_panic_far","crowd_shaken","crowd_gasp","crowd_scream"};
    for(int i=0;i<5;++i) crowds[i]=b.find(names[i]);
}
inline Take silent(int,Kind,int,uint32_t,int) { return {-1,0}; }
inline Take take(int v,Kind k,int l,uint32_t seed,int attempt) {
    int h=table[v][k+l];
    if(h<0) return {-1,0};
    const auto& q=loaded->groups()[h];
    if(unsigned(attempt)>=q.count) return {-1,0};
    int clip=int(q.first+(seed+attempt)%q.count);
    const auto& c=loaded->clip(clip);
    return {clip,float(c.frames)/c.rate};
}
} }
