// Sidecars are made from the spoken take, independent of subtitle language.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

namespace trmod { namespace lip {
struct Shape { float jaw=0,round=0,wide=0,bite=0; };
struct Cue { int start=0,end=0; Shape from,to; bool silence=false; };
struct Profile { int indices=0,joint=0; float y=0,z=0,width=0; };
struct Speaker { Profile face; float x=0,y=0,z=0; Shape shape; float smile=0,brow=0,lid=0; };

inline bool phone(const char* id,Cue& c) {
    static constexpr Shape shut{}, ah{.85f,0,.11f}, ee{.32f,0,.92f}, eh{.58f,0,.57f},
        neutral{.39f,0,.15f}, oo{.28f,1,0}, oh{.72f,.76f,0}, teeth{.1f,0,.5f},
        tip{.21f,0,.28f}, bite{.08f,0,.18f,1.f}, sh{.21f,.58f,0},
        back{.27f,0,.09f}, r{.26f,.39f,0};
    struct Pair { const char* name; Shape a,b; };
    static constexpr Pair table[]={
        {"SIL",shut,shut},{"M",shut,shut},{"B",shut,shut},{"P",shut,shut},
        {"F",bite,bite},{"V",bite,bite},{"TH",tip,tip},{"DH",tip,tip},
        {"T",tip,tip},{"D",tip,tip},{"N",tip,tip},{"L",tip,neutral},{"S",teeth,teeth},{"Z",teeth,teeth},
        {"CH",sh,sh},{"JH",sh,sh},{"SH",sh,sh},{"ZH",sh,sh},
        {"K",back,back},{"G",back,back},{"NG",back,back},{"HH",neutral,neutral},
        {"W",oo,oo},{"R",r,r},{"Y",ee,ee},{"AA",ah,ah},{"AE",eh,ah},{"AH",neutral,neutral},
        {"AO",oh,oh},{"AW",ah,oo},{"AY",ah,ee},{"EH",eh,eh},{"ER",r,r},{"EY",eh,ee},
        {"IH",ee,neutral},{"IY",ee,ee},{"OW",oh,oo},{"OY",oh,ee},{"UH",r,oo},{"UW",oo,oo}
    };
    for(auto& t:table)if(!std::strcmp(t.name,id)){ c.from=t.a;c.to=t.b;c.silence=!std::strcmp(id,"SIL");return true; }
    return false;
}
inline uint32_t crc(const std::vector<uint8_t>& wav) {
    uint32_t n=~0u;
    for(auto v:wav) {
        n^=v;
        for(int j=0;j<8;++j)n=(n>>1)^((0u-(n&1))&0xedb88320u);
    }
    return ~n;
}
inline bool decode(const std::vector<uint8_t>& data,const std::vector<uint8_t>& wav,
                   int length,std::vector<Cue>& out){
    out.clear();
    if(data.size()<20 || data.size()>8+12*4096 || (data.size()-8)%12 || std::memcmp(data.data(),"LIP1",4))return false;
    auto u32=[&](size_t i){uint32_t n;std::memcpy(&n,data.data()+i,4);return n;};
    if(u32(4)!=crc(wav))return false;
    std::vector<Cue> cues;
    int last=0;
    for(size_t i=8;i<data.size();i+=12){
        Cue c;
        c.start=int(u32(i)); c.end=int(u32(i+4));
        if(c.start<last || c.end<=c.start || c.end>length || data[i+11] ||
           !phone(reinterpret_cast<const char*>(data.data()+i+8),c))return false;
        cues.push_back(c);
        last=c.end;
    }
    out.swap(cues);
    return true;
}
// Let a long mime or sound effect play before revealing the answer.
inline int lead(const std::vector<Cue>& cues) {
    for(const auto& c:cues)if(!c.silence)
        return c.start>=600 && cues.back().end-c.start>=1400 ? c.start : 0;
    return 0;
}
inline Shape blend(Shape a,Shape b,float t){
    t=t<=0?0:t>=1?1:t*t*(3-2*t);
    auto mix=[t](float x,float y){return x+(y-x)*t;};
    return {mix(a.jaw,b.jaw),mix(a.round,b.round),mix(a.wide,b.wide),mix(a.bite,b.bite)};
}
// Anticipate the next consonant without losing bilabial closures on short phones.
inline Shape sample(const std::vector<Cue>& cues,int ms) {
    auto p=std::lower_bound(cues.begin(),cues.end(),ms,[](const Cue& c,int t){return c.end<=t;});
    if(p==cues.end() || ms<p->start)return {};
    const int span=p->end-p->start;
    Shape result=blend(p->from,p->to,(float(ms-p->start)/span-.18f)*1.55f);
    const int ease=(std::min)(55,span/3);
    if(ease && ms>=p->end-ease){
        auto next=p+1;
        Shape to=next!=cues.end() && next->start==p->end ? next->from : Shape{};
        if(p->from.jaw==0) return result;
        result=blend(result,to,float(ms-p->end+ease)/ease);
    }
    if(p!=cues.begin() && (p-1)->to.jaw==0 && ease && ms<p->start+ease)
        result=blend({},result,float(ms-p->start)/ease);
    return result;
}
} }
