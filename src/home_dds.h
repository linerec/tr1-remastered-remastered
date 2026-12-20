// Home picture recipes. Input files come only from the verified source table.
// The sand and facade treatments follow sandtex.py and town.textures(). The
// encoder below is independent of texconv, drivers and GPU availability.
#pragma once

#include "model.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <vector>

namespace trmod::homebuild::dds {
using Bytes = std::vector<unsigned char>;
using RGB = std::array<int,3>;
using Image = std::vector<RGB>;
constexpr int edge = 512;
constexpr size_t fileBytes = 349588;

inline Image decode(const Bytes& bytes) {
    uint32_t header[37];
    if (bytes.size()!=fileBytes) throw std::runtime_error("invalid Home DDS length");
    std::memcpy(header,bytes.data(),sizeof header);
    if (header[0]!=0x20534444 || header[1]!=124 || header[3]!=edge || header[4]!=edge ||
        header[7]!=6 || header[21]!=0x30315844 || header[32]!=98 || header[33]!=3 || header[35]!=1)
        throw std::runtime_error("expected 512 square BC7_UNORM DDS");
    Image rgb(edge*edge);
    size_t offset=sizeof header;
    for (int y=0;y<edge;y+=4) for (int x=0;x<edge;x+=4) {
        uint32_t pixels[16];
        bc7_block(&bytes[offset],pixels);
        offset+=16;
        for (int i=0;i<16;++i) {
            auto& p=rgb[(y+i/4)*edge+x+i%4];
            for (int c=0;c<3;++c) p[c]=(pixels[i]>>(8*c))&255;
        }
    }
    // The TR3 facade alpha channel is a material mask. Treat RGB as straight
    // colour even when the mask is zero. The atlas itself is fully opaque.
    return rgb;
}

inline void paste(Image& dst, int side, const Image& tile, int slot) {
    const int n=side/2;
    const int at=(slot/2)*n*side+(slot%2)*n;
    for (int y=0;y<n;++y) std::copy_n(&tile[y*n],n,&dst[at+y*side]);
}

// Half-scale Lanczos3, symmetric Q22 taps. Renormalize at the borders,
// filtering across the seams of the four clock face tiles as one image.
inline Image reduce(const Image& src, int n) {
    constexpr int taps[]={15473,63150,-142601,-279497,568350,1872276,
                         1872276,568350,-279497,-142601,63150,15473};
    auto pass=[&](const Image& in,int rows) {
        Image out(rows*(n/2));
        for (int x=0;x<n/2;++x) {
            int first=2*x-5;
            int a=std::max(0,-first), b=std::min(12,n-first);
            int total=0;
            for (int i=a;i<b;++i) total+=taps[i];
            for (int y=0;y<rows;++y) {
                RGB v{};
                for (int i=a;i<b;++i) {
                    const auto& p=in[y*n+first+i];
                    for (int c=0;c<3;++c) v[c]+=p[c]*taps[i];
                }
                for (int& c:v) c=std::clamp((c+total/2)/total,0,255);
                out[x*rows+y]=v;
            }
        }
        return out;
    };
    return pass(pass(src,n),n/2);
}

// Divide out large gradients using three reflect-padded 73x73 running
// means. Work one channel at a time. The edge blends into a half-tile
// translation; the middle keeps the original grain.
inline void sand(Image& rgb) {
    constexpr int radius=edge/14;
    constexpr int width=radius*2+1;
    constexpr int n=edge*edge;
    std::vector<double> weights(n), low(n), temp(n);
    for (int i=0;i<n;++i) {
        int x=i%edge,y=i/edge;
        int d=std::min({x,edge-1-x,y,edge-1-y});
        double t=std::max(0.0,1.0-d/(edge*0.22));
        weights[i]=t*t*(3-2*t);
    }
    auto reflect=[](int x) { return x<0 ? -x : x>=edge ? edge*2-2-x : x; };
    for (int c=0;c<3;++c) {
        double mean=0;
        for (int i=0;i<n;++i) mean+=(low[i]=rgb[i][c]);
        mean/=n;
        for (int pass=0;pass<6;++pass) {
            for (int x=0;x<edge;++x) {
                double sum=0;
                for (int j=-radius;j<=radius;++j) sum+=low[reflect(j)*edge+x];
                for (int y=0;y<edge;++y) {
                    temp[x*edge+y]=sum/width;
                    sum+=low[reflect(y+1+radius)*edge+x]-low[reflect(y-radius)*edge+x];
                }
            }
            low.swap(temp);
        }
        for (int i=0;i<n;++i)
            low[i]=std::min(255.0,rgb[i][c]/std::max(1.0,low[i])*mean);
        double blended=0;
        for (int i=0;i<n;++i) {
            int other=i^(edge/2)^(n/2);
            double w=weights[i];
            temp[i]=low[i]*(1-w)+low[other]*w;
            blended+=temp[i];
        }
        blended/=n;
        for (int i=0;i<n;++i) {
            double w=weights[i];
            double result=blended+(temp[i]-blended)*(1+1.4*w*(1-w));
            rgb[i][c]=static_cast<int>(std::clamp(result,0.0,255.0));
        }
    }
}

inline int distance2(const RGB& a,const RGB& b) {
    int d=0;
    for (int c=0;c<3;++c) { int delta=a[c]-b[c]; d+=delta*delta; }
    return d;
}

// Mode 6 carries a single line of 16 colours; mode 1 uses two lines of 8.
// Start from farthest endpoints, then fit by least squares in integer
// arithmetic so the recipe's SHA-256 is reproducible across CPUs.
struct Fit {
    RGB lo{}, hi{};
    int index[16]{};
    int error=0;
    int parity=0;
};
inline Fit fit(const RGB* p, unsigned mask, bool split) {
    constexpr int w3[]={0,9,18,27,37,46,55,64};
    constexpr int w4[]={0,4,9,13,17,21,26,30,34,38,43,47,51,55,60,64};
    const int* weights=split ? w3 : w4;
    int steps=split ? 8 : 16;
    int first=0;
    while (!(mask&(1u<<first))) ++first;
    RGB a=p[first],b=a;
    for (int pass=0;pass<2;++pass) {
        int farthest=-1;
        a=b;
        for (int i=0;i<16;++i) if (mask&(1u<<i)) {
            int d=distance2(p[i],a);
            if (d>farthest) { b=p[i]; farthest=d; }
        }
    }
    Fit best;
    best.error=4000000;
    for (int pass=0;pass<3;++pass) {
        Fit f;
        // Mode 1 shares a parity bit for both endpoints within a subset.
        // Mode 6 uses odd endpoints to keep both alpha values at 255.
        auto quant=[&](int v,int bit) {
            if (!split) return v|1;
            int q=std::clamp((v+2-(v>>7)-bit*2)/4,0,63);
            return (q<<2)|(bit<<1)|(q>>5);
        };
        int minError=4000000;
        for (int bit=split ? 0 : 1;bit<=1;++bit) {
            RGB l{},h{};
            for (int c=0;c<3;++c) { l[c]=quant(a[c],bit); h[c]=quant(b[c],bit); }
            int mse=distance2(l,a)+distance2(h,b);
            if (mse<minError) { minError=mse; f.lo=l; f.hi=h; f.parity=bit; }
        }
        RGB colors[16];
        for (int k=0;k<steps;++k) for (int c=0;c<3;++c)
            colors[k][c]=(f.lo[c]*(64-weights[k])+f.hi[c]*weights[k]+32)/64;
        int ll=0,lh=0,hh=0;
        RGB lp{},hp{};
        for (int i=0;i<16;++i) if (mask&(1u<<i)) {
            int d=4000000;
            for (int k=0;k<steps;++k) {
                int e=distance2(p[i],colors[k]);
                if (e<d) { d=e; f.index[i]=k; }
            }
            f.error+=d;
            int h=weights[f.index[i]], l=64-h;
            ll+=l*l; lh+=l*h; hh+=h*h;
            for (int c=0;c<3;++c) { lp[c]+=l*p[i][c]; hp[c]+=h*p[i][c]; }
        }
        if (f.error>=best.error) break;
        best=f;
        int64_t det=int64_t(ll)*hh-int64_t(lh)*lh;
        if (!det || !f.error) break;
        auto solve=[&](int64_t v) {
            return static_cast<int>(std::clamp<int64_t>((64*v+det/2)/det,0,255));
        };
        for (int c=0;c<3;++c) {
            a[c]=solve(int64_t(hh)*lp[c]-int64_t(lh)*hp[c]);
            b[c]=solve(int64_t(ll)*hp[c]-int64_t(lh)*lp[c]);
        }
    }
    int anchor=mask&1u ? 0 : 15;
    if (best.index[anchor]>=steps/2) {
        std::swap(best.lo,best.hi);
        for (int& k:best.index) k=steps-1-k;
    }
    return best;
}

inline void encodeBlock(unsigned char* out,const RGB* p) {
    // BC7 partitions 0..15 all have anchors 0 and 15.
    constexpr unsigned parts[]={0xCCCC,0x8888,0xEEEE,0xECC8,0xC880,0xFEEC,0xFEC8,0xEC80,
                                0xC800,0xFFEC,0xFE80,0xE800,0xFFE8,0xFF00,0xFFF0,0xF000};
    Fit a=fit(p,65535,false),b;
    int best=a.error, part=-1;
    for (int k=0;k<16 && best>96;++k) {
        Fit l=fit(p,65535^parts[k],true);
        if (l.error>=best) continue;
        Fit h=fit(p,parts[k],true);
        if (l.error+h.error<best) { a=l; b=h; best=l.error+h.error; part=k; }
    }
    unsigned pos=0;
    std::memset(out,0,16);
    auto put=[&](int value,int bits) {
        for (int i=0;i<bits;++i,++pos) out[pos/8]|=static_cast<unsigned char>(((value>>i)&1)<<(pos%8));
    };
    if (part<0) {
        put(64,7);
        for (int c=0;c<3;++c) { put(a.lo[c]>>1,7); put(a.hi[c]>>1,7); }
        put(65535,16); // alpha endpoints and both P-bits
        for (int i=0;i<16;++i) put(a.index[i],i==0 ? 3 : 4);
    } else {
        put(2,2);
        put(part,6);
        for (int c=0;c<3;++c) {
            put(a.lo[c]>>2,6); put(a.hi[c]>>2,6);
            put(b.lo[c]>>2,6); put(b.hi[c]>>2,6);
        }
        put(a.parity,1); put(b.parity,1);
        for (int i=0;i<16;++i) put((parts[part]&(1u<<i)) ? b.index[i] : a.index[i],i==0 || i==15 ? 2 : 3);
    }
}

inline Bytes encode(Image rgb) {
    const uint32_t header[37]={0x20534444,124,0xa1007,edge,edge,edge*edge,1,6,
        0,0,0,0,0,0,0,0,0,0,0,32,4,0x30315844,0,0,0,0,0,0x401008,0,0,0,0,98,3,0,1,0};
    Bytes out(fileBytes);
    std::memcpy(out.data(),header,sizeof header);
    size_t off=sizeof header;
    for (int n=edge;n>=16;n/=2) {
        for (int y=0;y<n;y+=4) for (int x=0;x<n;x+=4) {
            RGB p[16];
            for (int i=0;i<16;++i) p[i]=rgb[(y+i/4)*n+x+i%4];
            encodeBlock(&out[off],p);
            off+=16;
        }
        if (n==16) break;
        for (int y=0;y<n/2;++y) for (int x=0;x<n/2;++x) {
            int i=y*2*n+x*2;
            for (int c=0;c<3;++c)
                rgb[y*(n/2)+x][c]=(rgb[i][c]+rgb[i+1][c]+rgb[i+n][c]+rgb[i+n+1][c]+2)/4;
        }
    }
    return out;
}

inline Bytes build(unsigned id,const std::vector<Bytes>& sources,const std::vector<unsigned>& ids) {
    const size_t count=id==1188 ? 1 : (id==1204 || id==1205) ? 4 : id==1206 ? 7 : 0;
    if (!count || ids.size()!=count) throw std::runtime_error("unknown Home DDS layout");
    for (unsigned i:ids) if (i>=sources.size()) throw std::runtime_error("missing Home DDS input");
    auto load=[&](int k) { return decode(sources[ids[k]]); };
    if (id==1188) {
        Image rgb=load(0);
        sand(rgb);
        return encode(std::move(rgb));
    }
    Image atlas(edge*edge);
    if (id==1206) {
        // The clock occupies slot 1. Its four quadrants are the last four inputs.
        Image clock(4*edge*edge);
        for (int i=0;i<4;++i) paste(clock,2*edge,load(3+i),i);
        paste(atlas,edge,reduce(reduce(clock,edge*2),edge),1);
        for (int i=0;i<3;++i) paste(atlas,edge,reduce(load(i),edge),i==0 ? 0 : i+1);
    } else {
        for (int i=0;i<4;++i) paste(atlas,edge,reduce(load(i),edge),i);
    }
    return encode(std::move(atlas));
}
} // namespace trmod::homebuild::dds
