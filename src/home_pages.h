// Classic imported object pages and UVs. Match objimport.Packer's shelf
// allocation and nearest_index's first-hit colour tie break.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace trmod::homebuild::pages {
using Bytes = std::vector<unsigned char>;
using Sources = std::vector<Bytes>;
constexpr unsigned firstPage=25, pageCount=27;
constexpr unsigned firstObject=1205, objectCount=2567;

inline void expect(bool valid) {
    if (!valid) throw std::runtime_error("invalid classic Home texture recipe");
}
inline uint16_t u16(const Bytes& data,size_t offset) {
    expect(offset<=data.size() && data.size()-offset>=2);
    return static_cast<uint16_t>(data[offset]|(data[offset+1]<<8));
}
inline uint32_t u32(const Bytes& data,size_t offset) {
    return u16(data,offset)|(uint32_t(u16(data,offset+2))<<16);
}
struct Reader {
    const Bytes& data;
    size_t pos=0;
    uint32_t next() { auto n=u32(data,pos); pos+=4; return n; }
    uint16_t shortValue() { auto n=u16(data,pos); pos+=2; return n; }
};

using Color = std::array<int,3>;
using Palette = std::array<Color,256>;
inline Palette readPalette(const Bytes& src,size_t off) {
    expect(off<=src.size() && src.size()-off>=768);
    Palette pal{};
    for (auto& rgb:pal) for (int& c:rgb) c=std::min(255,4*src[off++]);
    return pal;
}
inline unsigned char nearest(const Palette& dst,const Color& rgb) {
    int error=3*256*256;
    unsigned best=0;
    for (unsigned i=1;i<256;++i) {
        int d=0;
        for (int c=0;c<3;++c) { int x=dst[i][c]-rgb[c]; d+=x*x; }
        if (d<error) { error=d; best=i; }
    }
    return static_cast<unsigned char>(best);
}
inline std::array<unsigned char,256> remap(const Palette& dst,const Palette& src) {
    std::array<unsigned char,256> lut{};
    for (unsigned i=1;i<256;++i) lut[i]=nearest(dst,src[i]);
    return lut;
}

struct Region {
    size_t at;
    unsigned tile,corners,left,top,width,height;
};
inline Region region(const Bytes& src,size_t table,unsigned index,unsigned tiles) {
    expect(index<u32(src,table));
    size_t at=table+4+index*20;
    expect(at+20<=src.size());
    unsigned tile=u16(src,at+2)&32767;
    expect(tile<tiles);
    unsigned corners=u32(src,at+16) ? 4 : 3;
    unsigned left=255,top=255,right=0,bottom=0;
    for (unsigned k=0;k<corners;++k) {
        unsigned u=src[at+5+4*k],v=src[at+7+4*k];
        left=std::min(left,u); top=std::min(top,v);
        right=std::max(right,u); bottom=std::max(bottom,v);
    }
    unsigned w=right-left+1,h=bottom-top+1;
    return {at,tile,corners,left,top,w,h};
}

// One pass produces both the 8-bit pages and their relocated object
// texture records. Compute only the requested output to limit scratch.
inline Bytes pack(const Bytes& meta,const Sources& sources,bool makeTiles) {
    Reader r{meta};
    expect(r.next()==0x31534750); // PGS1
    const unsigned gym=r.next();
    expect(gym<sources.size());
    const auto palette=readPalette(sources[gym],r.next());
    const unsigned groups=r.next();
    expect(groups<=objectCount);
    Bytes out(makeTiles ? 65536*pageCount : 20*objectCount);
    unsigned x=0,y=0,row=0,page=0,count=0;
    for (unsigned group=0;group<groups;++group) {
        unsigned id=r.next();
        expect(id<sources.size());
        const auto& src=sources[id];
        const auto lut=remap(palette,readPalette(src,r.next()));
        const size_t table=r.next();
        unsigned n=r.next();
        expect(n && n<=objectCount-count);
        size_t origin=u32(src,0)==0x20 ? 8 : 4+768+1024+4;
        unsigned tiles=u32(src,origin-4);
        for (unsigned j=0;j<n;++j,++count) {
            unsigned index=r.shortValue();
            auto [at,tile,corners,left,top,w,h]=region(src,table,index,tiles);
            if (x+w>256) { x=0; y+=row; row=0; }
            if (y+h>256) { ++page; x=y=row=0; }
            expect(page<pageCount);
            if (makeTiles) {
                size_t from=origin+size_t(tile)*65536+top*256+left;
                size_t to=page*65536+y*256+x;
                expect(from+(h-1)*256+w<=src.size());
                for (unsigned dy=0;dy<h;++dy) for (unsigned dx=0;dx<w;++dx)
                    out[to+dy*256+dx]=lut[src[from+dy*256+dx]];
            } else {
                unsigned p=count*20;
                std::copy_n(&src[at],20,&out[p]);
                out[p+2]=static_cast<unsigned char>(firstPage+page);
                out[p+3]=0;
                for (unsigned k=0;k<corners;++k) {
                    out[p+5+4*k]=static_cast<unsigned char>(src[at+5+4*k]-left+x);
                    out[p+7+4*k]=static_cast<unsigned char>(src[at+7+4*k]-top+y);
                }
            }
            x+=w;
            row=std::max(row,h);
        }
    }
    expect(count==objectCount && page+1==pageCount && r.pos==meta.size());
    return out;
}
inline Bytes build(const Bytes& meta,const Sources& sources) { return pack(meta,sources,true); }
inline Bytes objects(const Bytes& meta,const Sources& sources) { return pack(meta,sources,false); }
} // namespace trmod::homebuild::pages
