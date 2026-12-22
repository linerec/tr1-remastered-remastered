// A town of one own triangle on a first build of one triangle. Needs no game.
#pragma once
#include "../src/home_town.h"
#include <cassert>

inline void homeTownTests() {
    using namespace trmod::homebuild;
    using town::Bytes;
    auto dword=[](Bytes& out,unsigned v) {
        for (int k=0;k<4;++k) out.push_back(static_cast<unsigned char>(v>>(8*k)));
    };
    auto rejects=[](auto task) {
        try { task(); } catch (const std::runtime_error&) { return true; }
        return false;
    };
    // The first build: a head of four bytes, one triangle, four vertices of which it draws three.
    Bytes base{'H','E','A','D'};
    for (unsigned v:{3u,4u,0u,1u,3u}) dword(base,v);
    for (unsigned v=0;v<4;++v) for (unsigned k=0;k<20;++k) base.push_back(static_cast<unsigned char>(10*v+k));

    Bytes head;
    for (unsigned v:{town::magic+1,4u,4u,1u,4u,0u}) dword(head,v);
    const Bytes kinds{0,1}, place{0,0}, count{1,1};
    // Two new vertices and one of the first build; then a correction of vertex 1.
    const Bytes own{0,0,1<<1|1}, step{2};
    Bytes payload;
    for (unsigned v:{town::magic,3u,4u,2u,6u,3u,2u,0u,1u,unsigned(head.size()),2u,2u,3u,1u,4u,0u}) dword(payload,v);
    const Bytes* parts[]={&head,&kinds,&place,&count,&own};
    for (const Bytes* b:parts) payload.insert(payload.end(),b->begin(),b->end());
    for (int v:{5,-2,7,0,300,1}) { payload.push_back(static_cast<unsigned char>(v)); payload.push_back(static_cast<unsigned char>(v>>8)); }
    for (unsigned k=0;k<14;++k) { payload.push_back(static_cast<unsigned char>(k)); payload.push_back(static_cast<unsigned char>(100+k)); }
    payload.insert(payload.end(),step.begin(),step.end());
    for (unsigned k=0;k<20;++k) payload.push_back(k==19 ? 255 : 0);

    const Bytes out=town::build(payload,{},{},base,4096);
    auto u=[&](size_t at) { unsigned v; std::memcpy(&v,&out[at],4); return v; };
    auto s=[&](size_t at) { short v; std::memcpy(&v,&out[at],2); return v; };
    assert(out.size()==4+8+24+6*20 && out[0]=='H' && u(4)==6 && u(8)==6);
    const unsigned want[]={0,1,3,4,5,1};
    for (int k=0;k<6;++k) assert(u(12+4*k)==want[k]);
    const size_t v=36;
    assert(out[v+20]==10 && out[v+39]==28 && out[v+60]==30);
    assert(s(v+80)==5 && s(v+82)==7 && s(v+84)==300 && s(v+100)==3 && s(v+102)==7 && s(v+104)==301);
    assert(out[v+86]==0 && out[v+99]==13 && out[v+106]==100 && out[v+119]==113);

    // Damage anywhere is refused, never read past.
    assert(rejects([&] { town::build(payload,{},{},base,out.size()-1); }));
    for (size_t cut:{size_t(1),size_t(20),payload.size()-60}) {
        Bytes bad(payload.begin(),payload.end()-cut);
        assert(rejects([&] { town::build(bad,{},{},base,4096); }));
    }
    Bytes bad=payload;
    bad[64+head.size()+2+2+2+2]=9<<1|1;   // a vertex the first build does not have
    assert(rejects([&] { town::build(bad,{},{},base,4096); }));
    bad=payload;
    bad[4*7]=1;                           // a tree without its data
    assert(rejects([&] { town::build(bad,{},{},base,4096); }));
}
