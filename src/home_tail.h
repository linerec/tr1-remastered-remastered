#pragma once
// Navigation part of build_home.py / frontdoor._link_boxes. Both donor
// banks are SHA-checked by the caller. Only the list of box IDs is packaged.
#include <array>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace trmod { namespace homebuild { namespace home_tail {
using Bytes = std::vector<unsigned char>;
inline void require(bool ok) {
    if (!ok) throw std::runtime_error("invalid Home navigation");
}
inline int word(const Bytes& b, size_t off) {
    require(off < b.size() && b.size()-off >= 2);
    return b[off] | (b[off+1]<<8);
}
inline void append16(Bytes& b, unsigned v) {
    b.push_back((unsigned char)v);
    b.push_back((unsigned char)(v>>8));
}
inline void append32(Bytes& b, unsigned v) {
    append16(b,v);
    append16(b,v>>16);
}
inline void nav(Bytes& b,const Bytes& gym,const Bytes& assault,const Bytes& picks,size_t remain) {
    constexpr int oldCount=178, donorCount=562, selected=385;
    constexpr int count=oldCount+selected, oldOv=946, donorOv=4511;
    constexpr size_t gBox=962708+4, gOv=gBox+oldCount*20+4, gZone=gOv+oldOv*2;
    constexpr size_t aBox=3435544+4, aOv=aBox+donorCount*8+4, aZone=aOv+donorOv*2;
    const size_t start=b.size();
    require(gym.size()==3237128 && assault.size()==3471450 && picks.size()==selected*2 && remain>=27116);
    require(word(gym,gBox-4)==oldCount && word(assault,aBox-4)==donorCount);
    require(word(gym,gOv-4)==oldOv && word(assault,aOv-4)==donorOv);
    std::array<int, donorCount> map{};
    for (int i=0;i<selected;++i) {
        int id=word(picks,2*i);
        require(id<donorCount && !map[id]);
        map[id]=oldCount+i;
    }
    std::vector<unsigned> links;
    std::array<unsigned,count> index{};
    for (int i=0;i<oldOv;++i) links.push_back(word(gym,gOv+2*i));
    for (int i=0;i<oldCount;++i) index[i]=word(gym,gBox+i*20+18);
    for (int i=0;i<selected;++i) {
        int id=word(picks,2*i);
        int flags=word(assault,aBox+8*id+6);
        int k=flags&0x3fff;
        auto first=links.size();
        index[oldCount+i]=unsigned(first)|(flags&0xc000);
        for (;;) {
            require(k<donorOv && links.size()<4546);
            int v=word(assault,aOv+2*k++);
            require((v&32767)<donorCount);
            if (map[v&32767]) links.push_back(map[v&32767]);
            if (v&32768) break;
        }
        if (first==links.size()) links.push_back(oldCount+i);
        links.back()|=32768;
    }
    // Widened front entrance. Keep original lists, then add both directions.
    constexpr int hall=93, yard=540;
    auto connect=[&](int from,int to) {
        unsigned k=index[from]&0x3fff;
        size_t limit=links.size();
        index[from]=(index[from]&0xc000)|unsigned(limit);
        for (;;) {
            require(k<limit);
            unsigned v=links[k++];
            links.push_back(v&32767);
            if (v&32768) break;
        }
        links.push_back(32768u+to);
    };
    connect(hall,yard);
    connect(yard,hall);
    require(links.size()==4546);
    append32(b,count);
    // Hall crates removed by build_home.py now use the surrounding floor.
    constexpr int lowered[]={55,57,59,63,64,66,70,72,77,80,84,86,87,100};
    for (int i=0;i<oldCount;++i) {
        size_t offset=gBox+i*20;
        b.insert(b.end(),gym.begin()+offset,gym.begin()+offset+16);
        int floor=word(gym,offset+16);
        for (int id:lowered) if (i==id) floor=2560;
        append16(b,floor);
        append16(b,index[i]);
    }
    for (int i=0;i<selected;++i) {
        size_t p=aBox+8*word(picks,2*i);
        append32(b,(assault[p]-29)*1024);
        append32(b,(assault[p+1]-29)*1024-1);
        append32(b,(assault[p+2]+12)*1024);
        append32(b,(assault[p+3]+12)*1024-1);
        append16(b,word(assault,p+4));
        append16(b,index[oldCount+i]);
    }
    append32(b,unsigned(links.size()));
    for (unsigned v:links) append16(b,v);
    // Transfer normal and flipped ground/flying zones to TR1's six banks.
    constexpr int kinds[]={0,1,4,5,6,9};
    for (int n=0;n<6;++n) {
        std::array<unsigned,count> zone{};
        unsigned base=0;
        for (int i=0;i<oldCount;++i) {
            zone[i]=word(gym,gZone+2*(oldCount*n+i));
            if (zone[i]>=base) base=zone[i]+1;
        }
        for (int i=0;i<selected;++i) {
            int id=word(picks,2*i);
            zone[oldCount+i]=base+word(assault,aZone+2*(donorCount*kinds[n]+id));
        }
        for (auto v:zone) append16(b,v==zone[yard] ? zone[hall] : v);
    }
    require(b.size()-start==27116);
}
}}}
