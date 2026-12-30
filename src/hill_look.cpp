#include "hill_look.h"
#include <algorithm>
#include <cstring>

namespace trmod::hill_look {
static_assert(sizeof(Header)==120 && sizeof(Tree)==32 && sizeof(Vertex)==36 && sizeof(Crest)==24);
constexpr size_t samples=side*side;

bool Header::valid(size_t bytes) const {
    if (memcmp(magic,"KMSLOOK2",8) || width!=side || size!=pixels || !trees || trees>65536 ||
        !vertices || vertices>500000 || cards!=51 || !foam || foam>150000 || foam%3 ||
        tiles!=grounds || plants!=hill_look::plants || tile!=1024 || plant!=512) return false;
    unsigned remaining=vertices;
    for (auto n:count) {
        if (!n || n%3 || n>remaining) return false;
        remaining-=n;
    }
    for (auto n:layer) if (n>=256) return false;
    return !remaining && bytes==sizeof(Header)+samples*20+sizeof(Tree)*trees+sizeof(Vertex)*vertices+
           4*pixels*pixels*cards+sizeof(Crest)*foam+size_t(4)*tile*tile*tiles+size_t(4)*plant*plant*plants;
}

bool Data::read(FILE* f,const Hill& hill) {
    if (!f || !hill.samples || hill.u0 || hill.v0!=1024 || hill.nu<side || hill.nv!=side ||
        fseek(f,0,SEEK_END)) return false;
    long bytes=ftell(f);
    if (bytes<0 || fseek(f,0,SEEK_SET) || fread(&head,sizeof head,1,f)!=1 || !head.valid(bytes)) return false;
    auto take=[&](auto& list,size_t n) {
        list.resize(n);
        return fread(list.data(),sizeof(list[0]),n,f)==n;
    };
    if (!take(heights,samples) || !take(cover,samples*4) || !take(trees,head.trees) ||
        !take(vertices,head.vertices) || !take(pictures,head.cards*pixels*pixels) || !take(foam,head.foam) ||
        !take(ground,size_t(head.tile)*head.tile*head.tiles) || !take(sprigs,size_t(head.plant)*head.plant*head.plants)) return false;
    for (size_t i=0;i<samples;++i) {
        // The collision file has final say down to the last bit at the rim.
        if (!(std::abs(heights[i]*434-hill.samples[i])<1)) return false;
        heights[i]=hill.samples[i];
    }
    for (auto& t:trees) {
        const bool own=t.x>=0 && t.x<524288 && t.z>=524288 && t.z<1048576;      // the others stand in the country round it (fit_m_country)
        if (!(t.height>0 && t.height<32*434 && std::abs(t.x)<4.e6f && std::abs(t.z)<4.e6f && std::abs(t.y)<434000 &&
              t.seed>=0 && t.seed<=1 && t.model>=0 && t.model<models && t.model==int(t.model) &&
              std::abs(t.cs*t.cs+t.sn*t.sn-1)<.001f && (!own || std::abs(t.y-hill.at(t.x,t.z))<2))) return false;
        if (own) t.y=hill.at(t.x,t.z);
    }
    for (const auto& v:vertices) {
        for (float p:v.p) if (!(std::abs(p)<2)) return false;
        for (float n:v.n) if (!(std::abs(n)<1.01f)) return false;
        for (float u:v.uv) if (!(std::abs(u)<4)) return false;
        if (v.leaf!=0 && !(v.leaf>=1 && v.leaf<=2)) return false;      // bark, or one and how much light falls there
    }
    for (const auto& v:foam) {
        for (float p:v.p) if (!(std::abs(p)<1100000)) return false;
        for (float u:v.flow) if (!(std::abs(u)<4096)) return false;
    }
    return true;
}

std::vector<unsigned> slopes(const std::vector<unsigned>& tiles,int size,int count) {
    std::vector<unsigned> out(tiles.size());
    for (int k=0;k<count;++k) {
        const unsigned* p=tiles.data()+size_t(k)*size*size;
        auto* q=out.data()+size_t(k)*size*size;
        auto high=[&](int x,int y) { return int(p[(y&(size-1))*size+(x&(size-1))]>>24); };
        for (int y=0;y<size;++y) for (int x=0;x<size;++x) {
            const int dx=high(x-1,y)-high(x+1,y),dy=high(x,y-1)-high(x,y+1);
            auto put=[](int v) { return unsigned(std::clamp(128+v,1,255)); };
            q[y*size+x]=put(dx)|put(dy)<<8|0xFF000000u;
        }
    }
    return out;
}
void Ground::prepare(const unsigned* cover) {
    memset(clear32,255,sizeof clear32);
    memset(clear64,255,sizeof clear64);
    for (int x=0;x<32;++x) for (int z=0;z<32;++z) {
        unsigned least=255;
        for (int a=0;a<=32;++a) for (int b=0;b<=32;++b)
            least=(std::min)(least,cover[(32*x+a)*side+32*z+b]>>24);
        clear32[x][z]=(unsigned char)least;
        clear64[x/2][z/2]=(std::min)(clear64[x/2][z/2],clear32[x][z]);
    }
}
void Ground::visit(int x,int z,int width,float u,float v) {
    float pitch=width/16.f;
    float d=(std::max)(std::abs(x+width*.5f-u),std::abs(z+width*.5f-v))-width*.5f;
    if (width>1 && (d<48*pitch || (width==32 && clear32[x/32][z/32]<16) ||
                                   (width==64 && clear64[x/64][z/64]<248))) {
        int w=width/2;
        visit(x,z,w,u,v); visit(x+w,z,w,u,v);
        visit(x,z+w,w,u,v); visit(x+w,z+w,w,u,v);
    } else tiles[count++]={float(x),float(z),pitch};
}
void Ground::select(float x,float z) {
    count=0;
    // 4096 tiles at pitch 1. Below it each level splits at most 8 x 8 tiles.
    for (int i=0;i<1024;i+=64) for (int j=0;j<1024;j+=64) visit(i,j,64,x/512,z/512-1024);
}
}
