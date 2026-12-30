#pragma once
#include "hook_core.h"
namespace trmod { namespace hook {
struct Volume {
    int x,z,top,bottom,room;
    uint16_t* trigger;
    int next;
};
struct Level {
    int number=-1,flip=0,count=0,first[2048]{};
    Volume cuts[8192]{};
    uint16_t* pending[64]{};
    int flown=0;
    bool full=false,tracking=false,other[4096]{};
    V last{};
    unsigned bucket(int x,int z) const { return (unsigned(x)*73+unsigned(z)*139)&2047; }
    void add(int i,int j,int ceiling,int floor,int room,uint16_t* trigger) {
        if (count==8192) { full=true; return; }
        unsigned h=bucket(i,j);
        cuts[count]={i,j,ceiling,floor,room,trigger,first[h]};
        first[h]=++count;
    }
    template<class F> bool trace(V a,V b,F visit) const {
        int x=int(floorf(a.x/1024)),z=int(floorf(a.z/1024));
        V d=b-a;
        int dx=d.x>0?1:-1,dz=d.z>0?1:-1;
        float sx=d.x?1024/fabsf(d.x):1e12f,sz=d.z?1024/fabsf(d.z):1e12f;
        float tx=d.x?((x+(dx>0))*1024-a.x)/d.x:1e12f,tz=d.z?((z+(dz>0))*1024-a.z)/d.z:1e12f;
        float t=0;
        for (int cells=0;cells<64;++cells) {
            float e=lo(1,lo(tx,tz)), y0=a.y+t*d.y,y1=a.y+e*d.y;
            for (int k=first[bucket(x,z)];k;k=cuts[k-1].next) {
                const auto& q=cuts[k-1];
                if (x!=q.x || z!=q.z || hi(y0,y1)<q.top || lo(y0,y1)>q.bottom) continue;
                if (visit(q)) return true;
            }
            if (e>=1) return false;
            if (tx<tz) { x+=dx; tx+=sx; } else { z+=dz; tz+=sz; }
            t=e;
        }
        return true;
    }
};
struct Rule { bool cut=false; uint16_t* replay=nullptr; };
inline Rule decode(uint16_t* p,const bool* doors,bool second) {
    if (!p) return {};
    for (int i=0;i<8;++i) {
        uint16_t* start=p;
        int entry=*p++,kind=entry&31;
        if (kind==1 || kind==2 || kind==3) ++p;
        else if (kind==4) {
            int type=entry>>8&127;
            if (type==8) return {};                         // dummy
            if (type!=0 || second) return {true};        // TestTriggers verified only in one
            ++p;
            for (int n=0;n<64;++n) {
                unsigned word=*p++, action=(word>>10)&31;
                if (action==1) word=*p++;                   // camera has another word
                else if ((action==0 && doors[word&1023]) ||
                         (action>=3 && action<=7) || action==10 || action>11) return {true};
                if (word&32768) return {false,start};
            }
            return {true};
        } else if (kind!=5 && kind!=6) return {true};
        if (entry&32768) return {};
    }
    return {true};
}
} }
