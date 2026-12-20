// Tiny synthetic inputs. These tests do not need an installed game.
#pragma once
#include "../src/home_dds.h"
#include "../src/home_mesh.h"
#include "../src/home_tree.h"
#include "../src/home_wall.h"
#include <cassert>

inline void homeImportTests() {
    using namespace trmod::homebuild;
    using pages::Bytes;
    auto dword=[](Bytes& out,unsigned value) {
        meshes::word(out,value&65535);
        meshes::word(out,value>>16);
    };
    auto rejects=[](auto task) {
        try { task(); } catch (const std::runtime_error&) { return true; }
        return false;
    };

    // An opaque BC7 block must retain colour and alpha when decoded.
    dds::RGB pixels[16];
    for (int i=0;i<16;++i) pixels[i]={23,129,255};
    unsigned char encoded[16];
    uint32_t decoded[16];
    dds::encodeBlock(encoded,pixels);
    trmod::bc7_block(encoded,decoded);
    for (auto p:decoded) assert(p==0xffff8117u);
    assert(rejects([] { dds::build(1206,{},{}); }));
    assert(rejects([] { dds::build(1188,{{0}},{0}); }));

    // One source tile, one full-page object and a one-pixel triangle.
    // Colour 7 maps to destination 2. Zero remains transparent.
    constexpr unsigned pal=8+65536,table=pal+768,pointers=table+4+40,data=pointers+4;
    pages::Sources sources{Bytes(768),Bytes(data,0)};
    sources[0][2*3]=63;
    auto& src=sources[1];
    src[0]=32; src[4]=1; src[8]=7; src[pal+7*3]=63;
    src[table]=2;
    src[table+4+17]=255;
    src[table+4+19]=255;
    Bytes pg;
    for (unsigned u:{0x31534750u,0u,0u,1u,1u,pal,table,pages::objectCount}) dword(pg,u);
    for (unsigned i=0;i<pages::objectCount;++i) meshes::word(pg,i<26 ? 0 : 1);
    auto tiles=pages::build(pg,sources);
    auto objects=pages::objects(pg,sources);
    assert(tiles[0]==2 && tiles[1]==0 && tiles[26*65536+256]==2);
    assert(objects[27*20+2]==51 && objects[27*20+5]==1);
    assert(pages::u32(objects,27*20+16)==0);
    pg.pop_back();
    assert(rejects([&] { pages::build(pg,sources); }));

    // One vertex with a degenerate triangle. Flat mode moves this face
    // from the textured list to the coloured list and averages its texel.
    for (unsigned v:{0,0,0,0,0,1,5,6,7,0,0,1,0,0,0,1,0,0}) meshes::word(src,v);
    Bytes meta;
    for (unsigned u:{0x3148534du,0u,0u,36u,1u,0u,0u,1u,pal,table,data,pointers,2u,13u,1u})
        dword(meta,u);
    meshes::word(meta,0);
    auto flat=meshes::build(meta,sources);
    assert(pages::u16(flat,14)==19 && pages::u16(flat,22)==0);
    assert(pages::u16(flat,26)==1 && pages::u16(flat,34)==2);
    meta[48]=1;
    auto textured=meshes::build(meta,sources);
    assert(pages::u16(textured,22)==1 && pages::u16(textured,30)==pages::firstObject);
    src.pop_back();
    assert(rejects([&] { meshes::build(meta,sources); }));

    // Two tree parts and one placement. The first source vertex is one
    // unit to the right of the pivot. A quarter turn makes it point south.
    Bytes grove,assault;
    for (unsigned u:{0x31455254u,0u,trees::indexCount,trees::vertexCount,1u}) dword(grove,u);
    dword(assault,trees::indexCount);
    dword(assault,trees::vertexCount);
    for (unsigned part=0;part<2;++part) {
        unsigned base=part ? trees::trunk : 0;
        unsigned stop=part ? trees::vertexCount : trees::trunk;
        for (unsigned i=base;i<stop;++i) dword(grove,i);
        for (unsigned tri=0;tri<(part ? 3456u : 894u);++tri) {
            dword(grove,static_cast<unsigned>(assault.size()));
            for (unsigned k=0;k<3;++k) dword(assault,base+k);
        }
    }
    for (unsigned i=0;i<trees::vertexCount;++i) {
        for (unsigned n:{5633,2304,1536,0}) meshes::word(assault,n);
        assault.insert(assault.end(),{254,127,127,static_cast<unsigned char>(i<trees::trunk ? 21 : 22)});
        assault.insert(assault.end(),8,120);
    }
    double pose[]={0,0,100,2560,200,2,0,1,0.5,0.5,1,1};
    size_t old=grove.size();
    grove.resize(old+sizeof pose);
    std::memcpy(&grove[old],pose,sizeof pose);
    auto tree=trees::build(grove,assault);
    assert(pages::u16(tree.vertices,0)==100 && pages::u16(tree.vertices,4)==202);
    assert(tree.vertices[10]==254 && tree.vertices[11]==60 && tree.vertices[12]==120);
    assert(tree.vertices[trees::trunk*20+11]==61 && tree.vertices[trees::trunk*20+12]==60);
    assert(pages::u32(tree.indices,894*12)==trees::trunk);
    assert(pages::u16(tree.vertices,trees::trunk*20+2)==3435);
    grove.pop_back();
    assert(rejects([&] { trees::build(grove,assault); }));

    // Keep a single foliage card and grow it around the lowest point.
    walls::Mesh plants={{{-10,0,-10,0},{}},{{10,0,0,0},{}},{{0,30,10,0},{}}};
    walls::Range leaves{0,1,2};
    Bytes selection;
    for (unsigned n:{1,1,0}) dword(selection,n);
    walls::Reader reader{selection};
    walls::foliage(reader,plants,leaves);
    assert(plants[0].p[0]==-16 && plants[0].p[1]==-18 && plants[2].p[1]==30);

    // Cut the middle from a triangle. The two remaining pieces retain
    // the original layer, including on their interpolated vertices.
    walls::Mesh rock={{{-6,0,0,0},{}},{{6,0,0,0},{}},{{0,6,0,0},{}}};
    for (auto& vertex:rock) vertex.a[3]=231;
    walls::Range faces{0,1,2};
    walls::cut(rock,faces,{-1,-10,-10,1,10,10});
    assert(rock.size()==9 && faces.size()==6);
    assert(rock[4].p[0]==-1 && rock[6].p[0]==1 && rock[7].a[3]==231);
    assert(rejects([&] { walls::build(selection,{}); }));
}
