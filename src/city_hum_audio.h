#pragma once
#include "city_hum.h"
#include "city_folk_joy.h" // JOY folk
#include "city_mix.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <unordered_map>
namespace trmod { namespace hum_audio {
struct Range { int first=-1,count=0; };
inline const citymix::Bank* loaded;
inline std::vector<Range> takes;
inline Range loops[4];
inline std::unordered_map<std::string,Range> folk;                         // JOY folk: jf_WHO_WHEN
inline void bind(const citymix::Bank& bank) {
    std::unordered_map<std::string,Range> names;
    for(size_t i=bank.first_street();i<bank.count();++i) {
        auto& r=names[bank.street_name(int(i))];
        if(!r.count) r.first=int(i);
        if(r.first+r.count!=int(i)) return;
        ++r.count;
    }
    takes.resize((hum::words+hum::Sounds)*hum::Voices);
    char name[80];
    for(int i=0;i<hum::words+hum::Sounds;++i) for(int j=0;j<hum::Voices;++j) {
        if(i<hum::words) std::snprintf(name,sizeof name,"%s_%s",hum::lines[i].group,hum::voices[j]);
        else if(i-hum::words==hum::Ring) std::snprintf(name,sizeof name,"st_n_ring");
        else std::snprintf(name,sizeof name,"st_n_%s_%s",hum::sounds[i-hum::words],hum::voices[j]);
        takes[i*hum::Voices+j]=names[name];
    }
    const char* kinds[]={"mur_few","mur_some","mur_many","mur_in"};
    for(int i=0;i<4;++i) loops[i]=names[kinds[i]];
    folk.clear();
    for(const auto& n:names) if(!n.first.compare(0,3,"jf_")) folk.insert(n);
    loaded=&bank;
}
inline city::folk::Clip remark(const char* group,unsigned seed) {
    const auto r=folk.find(group);
    if(r==folk.end() || !r->second.count) return {};
    const int clip=r->second.first+int((seed>>8)%r->second.count);
    const auto& c=loaded->clip(clip);
    return {clip,float(c.frames)/c.rate,loaded->ima(c)+(c.frames+1)/2,int((c.frames+479)/480)};
}
inline hum::Take pick(int v,int line,uint32_t seed) {
    const auto& r=takes[(line<0?hum::words-1-line:line)*hum::Voices+v];
    if(!r.count) return {};
    int clip=r.first+int(seed%r.count);
    uint32_t numbers=0,rounds=0;
    for(int i=0;i<r.count;++i) {
        const char* meta=loaded->street_name(r.first+i)+64;
        uint32_t number,mask;
        std::memcpy(&number,meta,4);std::memcpy(&mask,meta+4,4);
        numbers|=1u<<number;rounds|=mask;
        if((seed>>31) && number==(seed&31)) clip=r.first+i;
    }
    float pause;
    std::memcpy(&pause,loaded->street_name(clip)+76,4);
    const auto& c=loaded->clip(clip);
    return {clip,float(c.frames)/c.rate,loaded->ima(c)+(c.frames+1)/2,int((c.frames+479)/480),pause,numbers,rounds};
}
struct Feed {
    decltype(&hum::recordings) choose;
    decltype(&hum::sounding) live;
    decltype(&hum::groups) groups;
    decltype(&hum::master) master;
    decltype(&city::folk::recordings) remarks;
    decltype(&city::folk::sounding) remark;
};
inline Feed feed{};
template<class Place,class Voices>
void mix(const citymix::Bank* bank,citymix::Scene& out,Place place,Voices voices) {
    if(!feed.live) return;
    feed.choose(loaded && loaded==bank?pick:nullptr);
    if(feed.remarks) feed.remarks(loaded && loaded==bank?remark:nullptr);
    if(!loaded || loaded!=bank) return;
    const hum::Speech* list;
    int n=feed.live(list);
    float gain=feed.master();
    for(int j=0;j<n && out.count<citymix::kPlays;++j) {
        const auto& c=list[j];
        if(size_t(c.clip)>=bank->count()) continue;
        auto& v=out.play[out.count++];
        v={};v.clip=uint16_t(c.clip);
        // Whoever stands at the ear is no louder than the street allows; the talk five metres on is still part of it.
        place(v,0xcb000000u|(c.key&0xffffff),c.p,(c.line==-1-hum::Ring?.20f:c.kind>=hum::Bump && c.kind<hum::Noise?.28f:.42f)*gain*c.gain,1.9f,24.f,c.kind==hum::Box && !c.open?1400.f:20000.f);
        v.send*=1.25f;                                                    // recorded close and dry: the houses have to answer
    }
    city::folk::Voice said;
    if(feed.remark && feed.remark(said) && size_t(said.clip)<bank->count() && out.count<citymix::kPlays) {
        auto& v=out.play[out.count++];
        v={};v.clip=uint16_t(said.clip);
        place(v,0xcd000000u|(said.key&0xffffff),said.p,.42f*gain,2.4f,30.f,20000.f);
        v.send*=1.25f;
    }
    float energy=0;
    for(int j=0;j<hum::Groups && out.count<citymix::kPlays;++j) {
        auto& g=feed.groups()[j];
        if(g.gain<=0) continue;
        auto r=loops[g.inside?3:g.people>20?2:g.people>7?1:0];
        if(!r.count) continue;
        auto& v=out.play[out.count++];
        v={};v.clip=uint16_t(r.first+j%r.count);v.bus=citymix::Beds;
        v.flags=citymix::Loop;v.pitch=.974f+.013f*j;
        place(v,0xcc000000u+j,g.p,.40f*gain*g.gain,15.f,85.f,6300.f);
        energy+=v.gain*v.gain;
    }
    if(energy<=0) return;
    float bed=0;
    for(int i=0;i<out.count;++i) {
        const auto& v=out.play[i];
        if((v.key>>24)==0x40 && voices(v)) bed+=v.gain*v.gain;
    }
    // Bank loops share a loudness reference. The voices of the old diffuse beds give way to those that stand somewhere;
    // wind, water and works keep what they have.
    float reference=(std::max)(.52f,2.f*bed);
    float share=(std::min)(1.f,reference/energy);
    float trim=std::sqrt((std::max)(.2f,1-energy*share/reference));
    float murmur=std::sqrt(share);
    for(int i=0;i<out.count;++i) {
        auto& v=out.play[i];
        if((v.key>>24)==0x40 && voices(v)) v.gain*=trim;
        else if((v.key>>24)==0xcc) v.gain*=murmur;
    }
}
} }
