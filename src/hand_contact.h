// Optional, versioned hand contact clips. No game pointers or solver types cross
// this boundary. Offsets from the hand mesh the player owns, one wrist per
// channel, 30 Hz or film ms. No position of that mesh is in the file.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
namespace trmod { namespace contactpose {
constexpr int width=1245, keys=3, maxRecords=64, models=7;
inline uint32_t id(const char* text){
    uint32_t value=2166136261u;
    if(!text || !*text)return 0;
    for(int i=0;text[i];++i){
        const char c=text[i];
        if(i>=32 || !((c>='a' && c<='z') || (c>='0' && c<='9') || c=='_'))return 0;
        value=(value^uint8_t(c))*16777619u;
    }
    return value;
}
struct Cue {
    uint32_t name=0;
    float phase=0;
    bool held=false;
};
struct Channel {
    std::atomic<uint64_t> packed{0};
    void set(Cue v={}) {
        uint64_t u=v.phase>0 && v.phase<=1 && v.name?uint64_t(std::lround(v.phase*65535)):0;
        packed.store(u?uint64_t(v.name)<<32 | uint64_t(v.held)<<16 | u:0,std::memory_order_release);
    }
    Cue get() const {
        const uint64_t x=packed.load(std::memory_order_acquire);
        return {uint32_t(x>>32),float(x&65535u)/65535.f,bool(x&65536u)};
    }
};
enum Feed {Film,Trial,Climb};
inline Channel& channel(int side,int feed=Film) {
    static Channel feeds[3][2];return feeds[feed][side];
}
// Her hands are lent to a climb: 0 no, 1 the resting ones (they close by the Climb cues), 3 the flat ones.
inline std::atomic<int>& lent() { static std::atomic<int> v{0}; return v; }
inline float ease(float x) {
    x=(std::max)(0.f,(std::min)(1.f,x));
    return x*x*(3-2*x);
}
// Sample absolutely, so rewinding or cutting into a grip never relies on
// the previous frame. A hold at zero is already carrying the prop.
template<class Holds>
Cue sample(const Holds& holds,const std::string& actor,int side,float ms){
    Cue result;
    int last=-1;
    for(const auto& h:holds){
        if(h.who!=actor || h.hand!=(side?"right":"left") || h.at<last)continue;
        const uint32_t key=h.prop.compare(0,4,"hgp_")==0?id(h.prop.c_str()+4):0;
        const float age=ms-float(h.at);
        if(age<0) {
            if(key && !result.held && age>-180 && (last<0 || ms-last>=140))
                return {key,.60f*ease((age+180)/180),false};
            break;
        }
        if(key){
            result={key,h.at==0?1.f:.60f+.40f*ease(age/120),true};
        }else if(h.prop=="none" && result.held && age<140){
            const float start=last<=0?1.f:.60f+.40f*ease(float(h.at-last)/120);
            result={result.name,start*(1-ease(age/140)),false};
        }else result={};
        last=h.at;
    }
    return result;
}
inline uint32_t checksum(const void* data,size_t n,uint32_t previous=1) {
    const auto* p=static_cast<const unsigned char*>(data);
    uint32_t lo=previous&65535u,hi=previous>>16;
    while(n){
        const size_t block=(std::min)(n,size_t(5552));n-=block;
        for(size_t j=0;j<block;++j){lo+=*p++;hi+=lo;}
        lo%=65521;hi%=65521;
    }
    return hi<<16|lo;
}
struct Record {
    uint32_t name,indices,right,tool,automatic;
    float centre[3], axes[3][3];
    bool valid() const {
        if(!name || (indices!=8436 && indices!=11016) || right>1 || tool>models ||
            automatic>1 || (automatic && (!right || !tool)))return false;
        for(float v:centre)if(!(std::abs(v)<=512))return false;
        for(int i=0;i<3;++i)for(int j=i;j<3;++j){
            float dot=0;
            for(int k=0;k<3;++k)dot+=axes[i][k]*axes[j][k];
            if(!(std::abs(dot-(i==j?1.f:0.f))<.001f))return false;
        }
        float det=0;
        for(int k=0;k<3;++k)det+=axes[0][k]*(axes[1][(k+1)%3]*axes[2][(k+2)%3]-axes[2][(k+1)%3]*axes[1][(k+2)%3]);
        return det>.998f;
    }
};
static_assert(sizeof(Record)==68,"HGP2 disk layout");
struct Atlas {
    std::vector<Record> list;
    int find(int count,int side,uint32_t key,int gear=0)const{
        for(size_t i=0;i<list.size();++i) {
            const auto& r=list[i];
            if(r.indices==uint32_t(count) && int(r.right)==side &&
                (key?r.name==key:(r.automatic && int(r.tool)==gear)))return int(i);
        }
        return -1;
    }
    bool load(FILE* fp,uint32_t tools,std::vector<float>& rows){
        uint32_t h[4]{};
        if(!fp || fread(h,4,4,fp)!=4 || h[0]!=0x32504748 || !h[1] || h[1]>maxRecords ||
            (h[2] && h[2]!=tools))return false;
        Atlas next;
        std::vector<float> pixels;
        uint32_t sum=1;
        for(uint32_t i=0;i<h[1];++i) {
            Record r{};
            if(fread(&r,1,sizeof(r),fp)!=sizeof(r) || !r.valid() || (r.tool && !h[2]) ||
                next.find(r.indices,r.right,r.name)>=0 || (r.automatic && next.find(r.indices,1,0,r.tool)>=0))return false;
            next.list.push_back(r);
            sum=checksum(&r,sizeof(r),sum);
            const size_t offset=pixels.size();
            pixels.resize(offset+keys*width*4);
            for(int k=0;k<keys;++k){
                float* row=pixels.data()+offset+k*width*4;
                const int n=r.indices==8436?937:1245;
                if(fread(row,16,n,fp)!=size_t(n))return false;
                sum=checksum(row,n*16,sum);
                for(int j=0;j<n;++j,row+=4)
                    if(!(std::abs(row[0])<160 && std::abs(row[1])<160 && std::abs(row[2])<160 &&
                        row[3]>=0 && row[3]<=1))return false;
            }
        }
        if(fgetc(fp)!=EOF || ferror(fp) || sum!=h[3])return false;
        rows.swap(pixels);list.swap(next.list);return true;
    }
};
} }
