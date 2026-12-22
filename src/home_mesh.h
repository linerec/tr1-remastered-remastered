// Classic mesh import. Re-read geometry, normals, faces and colours from
// each installed level and rebuild the Home face lists with relocated IDs.
#pragma once

#include "home_pages.h"
#include <map>

namespace trmod::homebuild::meshes {
using pages::Bytes;
using pages::Sources;
using pages::Reader;
using pages::Palette;
using pages::Color;
using pages::u16;
using pages::u32;

inline void check(bool ok) {
    if (!ok) throw std::runtime_error("invalid classic Home mesh import");
}
inline void word(Bytes& out,unsigned n) {
    check(n<=65535);
    out.push_back(static_cast<unsigned char>(n));
    out.push_back(static_cast<unsigned char>(n>>8));
}
inline void copyRange(Bytes& out,const Bytes& src,size_t start,size_t size) {
    check(start<=src.size() && size<=src.size()-start);
    out.insert(out.end(),src.begin()+start,src.begin()+start+size);
}
enum Mode : unsigned { Static, Textured, Flat8, Flat16 };

struct Group {
    const Bytes& src;
    const Palette& dst;
    size_t table;
    Mode mode;
    Palette colors;
    unsigned meanColor(unsigned index) const {
        const size_t origin=u32(src,0)==0x20 ? 8 : 4+768+1024+4;
        const unsigned tiles=u32(src,origin-4);
        auto rect=pages::region(src,table,index,tiles);
        const size_t pos=size_t(rect.tile)*65536+rect.top*256+rect.left;
        const size_t start=mode==Flat16 ? origin+size_t(tiles)*65536+2*pos : origin+pos;
        const size_t step=mode==Flat16 ? 2 : 1;
        check(start+step*((rect.height-1)*256+rect.width)<=src.size());
        Color sum{};
        int n=0;
        for (unsigned y=0;y<rect.height;++y) for (unsigned x=0;x<rect.width;++x) {
            size_t offset=start+step*(y*256+x);
            if (mode==Flat16) {
                unsigned px=u16(src,offset);
                if (!(px&32768)) continue;
                for (int k=0;k<3;++k) sum[k]+=((px>>(10-5*k))&31)*255/31;
            } else {
                unsigned px=src[offset];
                if (!px) continue;
                for (int k=0;k<3;++k) sum[k]+=colors[px][k];
            }
            ++n;
        }
        for (int& c:sum) c=n ? c/n : 128;
        return pages::nearest(dst,sum);
    }
};

struct FaceList { size_t start; unsigned count,stride; };
struct Importer {
    Bytes out;
    unsigned next=pages::firstObject;
    std::map<unsigned,unsigned> statics;
    std::map<std::pair<unsigned,unsigned>,unsigned> textures;
    void append(Reader& r,const Sources& sources,const Palette& palette,size_t targetSize) {
        unsigned id=r.next();
        check(id<sources.size());
        const auto& src=sources[id];
        auto colors=pages::readPalette(src,r.next());
        const size_t table=r.next(),data=r.next(),pointers=r.next();
        unsigned mode=r.next(),shift=r.next(),count=r.next();
        check(mode<=Flat16 && shift<=32767 && count && count<=2048);
        Group group{src,palette,table,Mode(mode),colors};
        if (mode==Flat16) {
            // The scenery importer uses TR2/TR3's second palette (RGBA8).
            check(src.size()>=4+768+1024);
            for (int k=0;k<256;++k) for (int c=0;c<3;++c)
                colors[k][c]=src[4+768+k*4+c];
        }
        auto lut=pages::remap(palette,colors);
        lut[0]=pages::nearest(palette,colors[0]);
        std::map<unsigned,unsigned> flat;
        for (unsigned m=0;m<count;++m) {
            while (out.size()%4) out.push_back(0);
            size_t offset=data+u32(src,pointers+4*r.shortValue());
            unsigned vertices=u16(src,offset+10);
            size_t cursor=offset+12+vertices*6;
            int normals=int16_t(u16(src,cursor));
            cursor+=2+(normals>0 ? normals*6 : -normals*2);
            size_t base=out.size();
            copyRange(out,src,offset,cursor-offset);
            if (shift) {
                // Align the bottom of the scenery prop to the HD pivot.
                for (unsigned k=0;k<=vertices;++k) {
                    size_t p=base+(k ? 12+6*(k-1) : 0)+2;
                    int y=std::clamp(int(int16_t(u16(out,p)))+int(shift),-32767,32767);
                    out[p]=static_cast<unsigned char>(y);
                    out[p+1]=static_cast<unsigned char>(unsigned(y)>>8);
                }
            }
            FaceList lists[4];
            for (unsigned j=0;j<4;++j) {
                unsigned n=u16(src,cursor),stride=(j&1) ? 8 : 10;
                lists[j]={cursor+2,n,stride};
                cursor+=2+n*stride;
                check(cursor<=src.size());
            }
            auto emit=[&](unsigned j) {
                auto list=lists[j];
                for (unsigned k=0;k<list.count;++k) {
                    size_t at=list.start+k*list.stride;
                    copyRange(out,src,at,list.stride-2);
                    unsigned face=u16(src,at+list.stride-2);
                    unsigned index=face&32767;
                    if (j>=2) {
                        unsigned c=(mode==Flat16 && face>=256) ? face>>8 : face&255;
                        word(out,lut[c]);
                    } else if (mode==Static) {
                        word(out,statics.at(index));
                    } else if (mode==Textured) {
                        auto& target=textures[{id,index}];
                        if (!target) target=next++;
                        word(out,target);
                    } else {
                        auto& target=flat[index];
                        if (!target) target=group.meanColor(index);
                        word(out,target);
                    }
                }
            };
            for (unsigned j=0;j<4;++j) {
                if (mode<Flat8) {
                    word(out,lists[j].count);
                    emit(j);
                } else if (j<2) {
                    word(out,0);
                } else {
                    word(out,lists[j].count+lists[j-2].count);
                    emit(j);
                    emit(j-2);
                }
            }
            check(out.size()<=targetSize);
        }
    }
};

inline Bytes build(const Bytes& meta,const Sources& sources) {
    Reader r{meta};
    check(r.next()==0x3148534D); // MSH1
    unsigned gym=r.next();
    check(gym<sources.size());
    auto dst=pages::readPalette(sources[gym],r.next());
    unsigned size=r.next(),groups=r.next(),first=r.next(),n=r.next();
    check(size && size<=1024*1024 && groups<=128 && first<=4096 && n<=4096-first);
    Importer loader;
    loader.out.reserve(size);
    for (unsigned k=0;k<n;++k) loader.statics.emplace(r.shortValue(),first+k);
    for (unsigned i=0;i<groups;++i) loader.append(r,sources,dst,size);
    check(r.pos==meta.size() && size-loader.out.size()<4);
    loader.out.resize(size);
    return std::move(loader.out);
}
} // namespace trmod::homebuild::meshes
