// Temporary visual poses for the matched Home build. Keep the item, its
// native animation clock, collision bounds and every source clip intact.
#pragma once
#include <atomic>
#include "game_tr1.h"
#include "street_ragdoll.h"

namespace trmod { namespace home_draw {
using Render = void(__fastcall*)(uint8_t*);
constexpr int player=street::capacity;
struct Sample {
    uint8_t* item=nullptr;
    uint8_t* table=nullptr;
    int16_t source=0, key=0, slot=0;
    bool cinema=false;
    bool loose=true;                        // no hand of hers holds anything (posture.h)
    int32_t tick=0;
    uint32_t thread=0;
    float upright=-1, stands=0;             // her carriage (posture.h) in this pose: how much of it (-1: as in the game's own state), and whether she only stands there
    float near_[2]={};                      // from how near a hand goes with her head (posture.h), 0: as in all our moves
    alignas(8) uint8_t data[sizeof(street::Frame)*2];
};
struct Cache {
    Sample sample[player+1]{};
    unsigned heroDraws=0, peopleDraws=0;
    std::atomic<unsigned> playerCalls{0};
    bool     playerUsedHome=false;
    int16_t  playerAnim=0, playerFrame=0, playerSplit=0;
};
inline Cache& cache() { static Cache c; return c; }
inline void clear() {
    for (auto& s:cache().sample) s.item=nullptr;
}
inline int16_t& field(uint8_t* item,int off) {
    return *reinterpret_cast<int16_t*>(item+off);
}
inline uint8_t* table() { return *reinterpret_cast<uint8_t**>(g_base+tr1::RVA_ANIMS_PTR); }
inline int32_t tick() { return *reinterpret_cast<int32_t*>(g_base+tr1::RVA_LEVEL_TIMER); }
inline bool stage(int index,uint8_t* item,int slot,const street::Frame& f,float upright=-1,float stands=0,bool loose=true,const float* near_=nullptr) {
    if (index<0 || index>player) return false;
    cache().sample[index].item=nullptr;
    if (!item || !table() || f.n<14 || f.n>27) return false;
    if (index==player ? slot!=1409 : (slot<1228 || slot>=1396) && (!street::driver(index) || slot!=1410+index-street::firstDriver)) return false;
    uint8_t* a=table()+slot*tr1::ANIM_STRIDE;
    auto data=*reinterpret_cast<uint8_t**>(a);
    if (!data || field(data,18)!=f.n || a[8]!=1 ||
        field(a,tr1::ANIM_FIRST_FRAME)!=0 || field(a,tr1::ANIM_FRAME_END)!=0) return false;
    auto& s=cache().sample[index];
    s.table=table();
    s.slot=int16_t(slot);
    s.source=field(item,tr1::ITEM_ANIM);
    s.key=field(item,tr1::ITEM_FRAME);
    s.tick=tick();
    s.thread=GetCurrentThreadId();
    s.upright=upright;
    s.stands=stands;
    s.cinema=false;
    s.loose=loose;
    for (int k=0; k<2; ++k) s.near_[k]=near_?near_[k]:0;
    const int bytes=street::bytes(f.n);
    std::memcpy(s.data,&f,bytes);
    std::memcpy(s.data+bytes,&f,bytes);
    s.item=item;
    return true;
}
// The engine can draw an actor repeatedly between control ticks. Never
// advance a spring or a clip here. Restore even if the original draw faults.
inline void render(int index,uint8_t* item,Render original) {
    if (index<0 || index>player) { original(item); return; }
    auto& s=cache().sample[index];
    if (!item || s.item!=item || s.thread!=GetCurrentThreadId() || !street::state().ready ||
        *reinterpret_cast<int32_t*>(g_base+tr1::RVA_LEVEL_NUMBER)!=0 || table()!=s.table ||
        uint32_t(tick())-uint32_t(s.tick)>1 || field(item,tr1::ITEM_ANIM)!=s.source ||
        field(item,tr1::ITEM_FRAME)!=s.key) {
        original(item);
        return;
    }
    auto& ptr=*reinterpret_cast<uint8_t**>(s.table+s.slot*tr1::ANIM_STRIDE);
    auto saved=ptr;
    ptr=s.data;
    field(item,tr1::ITEM_ANIM)=s.slot;
    field(item,tr1::ITEM_FRAME)=0;
    if (index==player) ++cache().heroDraws;
    else ++cache().peopleDraws;
    __try { original(item); }
    __finally {
        field(item,tr1::ITEM_ANIM)=s.source;
        field(item,tr1::ITEM_FRAME)=s.key;
        ptr=saved;
    }
}
} }
