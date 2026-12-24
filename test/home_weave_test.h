// A level packed anew: two known vertices of the first build, one own, one corrected. Needs no game.
#pragma once
#include "../src/home_weave.h"
#include <cassert>

inline void homeWeaveTests() {
    using namespace trmod::homebuild;
    using town::Bytes;
    auto dword=[](Bytes& out,unsigned v) {
        for (int k=0;k<4;++k) out.push_back(static_cast<unsigned char>(v>>(8*k)));
    };
    auto rejects=[](auto task) {
        try { task(); } catch (const std::runtime_error&) { return true; }
        return false;
    };
    // The first build: a head of four bytes, two triangles, four vertices.
    Bytes base{'H','E','A','D'};
    for (unsigned v:{6u,4u,0u,1u,3u,2u,1u,0u}) dword(base,v);
    for (unsigned v=0;v<4;++v) for (unsigned k=0;k<20;++k) base.push_back(static_cast<unsigned char>(10*v+k));

    // The new level: vertices 3, own, 0, 1 (its last byte changed); the first triangle of the first build, one of its own.
    Bytes head;
    for (unsigned v:{town::magic+1,4u,4u,1u,4u,0u}) dword(head,v);
    const Bytes count{1,1,2}, step{6,7,0}, fixStep{4}, part{6,4}, kinds{0,1}, length{1,1}, place{0}, code{1,0,0};
    Bytes payload;
    for (unsigned v:{weave::magic,6u,4u,4u,6u,4u,1u,3u,1u,1u,1u,2u,0u,unsigned(head.size()),3u,3u,1u,2u,2u,1u,3u,0u,0u,0u}) dword(payload,v);
    auto add=[&](const Bytes& b) { payload.insert(payload.end(),b.begin(),b.end()); };
    add(head); add(count); add(step);
    for (int v:{5,7,300}) { payload.push_back(static_cast<unsigned char>(v)); payload.push_back(static_cast<unsigned char>(v>>8)); }
    for (unsigned k=0;k<14;++k) payload.push_back(static_cast<unsigned char>(k));
    add(fixStep);
    for (unsigned k=0;k<20;++k) payload.push_back(k==19 ? 255 : 0);
    const size_t behind=payload.size();
    add(part); add(kinds); add(length); add(place); add(code);

    const size_t size=4+8+24+80;
    const Bytes out=weave::build(payload,{},{},base,size);
    auto u=[&](size_t at) { unsigned v; std::memcpy(&v,&out[at],4); return v; };
    assert(out.size()==size && out[0]=='H' && u(4)==6 && u(8)==4);
    const unsigned want[]={2,3,0,1,2,3};
    for (int k=0;k<6;++k) assert(u(12+4*k)==want[k]);
    const size_t v=36;
    short z;
    std::memcpy(&z,&out[v+24],2);
    assert(out[v]==30 && out[v+19]==49 && out[v+20]==5 && z==300 && out[v+26]==0 && out[v+39]==13);
    assert(out[v+40]==0 && out[v+59]==19 && out[v+60]==10 && out[v+78]==28 && out[v+79]==28);

    // Damage anywhere is refused, never read past.
    assert(rejects([&] { weave::build(payload,{},{},base,size+1); }));
    for (size_t cut:{size_t(1),size_t(30),payload.size()-100}) {
        const Bytes bad(payload.begin(),payload.end()-cut);
        assert(rejects([&] { weave::build(bad,{},{},base,size); }));
    }
    auto spoiled=[&](size_t at,unsigned char value) {
        Bytes bad=payload;
        bad[at]=value;
        return rejects([&] { weave::build(bad,{},{},base,size); });
    };
    assert(spoiled(96+head.size()+3,30));     // a vertex the first build does not have
    assert(spoiled(behind+6,2));              // the other triangle: its corner 2 is not in the new level
    assert(spoiled(behind+7,20));             // a corner before the part
    assert(spoiled(4*12,1));                  // a tree without its data
}
