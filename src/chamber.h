#pragma once
#include "chamber_sim.h"
#include <atomic>
#include <mutex>
#include <string>
#include <cmath>

namespace trmod::chamber {
inline std::atomic<bool> playing{false};
inline unsigned keysDown=0;
inline int axis=0;
inline unsigned poll(unsigned f,void* raw) {
    if (!playing.load(std::memory_order_relaxed)) return f;
    keysDown=f;
    if (auto* a=static_cast<short*>(raw)) { axis=a[0]; a[0]=a[1]=0; }
    return f & ~0x02001c7fu;
}
struct Picture {
    Run run;
    float origin[3]={}, c=0,s=0, lamps=0;
    bool set=false, seated=false, patient=false;
};
inline std::mutex lock;
inline Picture picture;
inline Picture read() { const std::lock_guard<std::mutex> hold(lock); return picture; }
inline void publish(const Picture& p) { const std::lock_guard<std::mutex> hold(lock); picture=p; }
inline float angle(int hand,float turn) { return (hand ? 1.f : -1.f)*turn*1.16f; }
inline int trial=0, part=0;
template<class Stream,class Teleport> bool test(Stream& in,Teleport tp) {
    std::string word;
    in>>word;
    if (word=="door") { tp(135950,2420,627037,253,.864); return true; }
    if (word=="book") { tp(137311,2420,628059,253,90.864); return true; }
    const char* names[]={"one","down","ears","first","second","four","vent","mist","third","rise","fourth","out","dummy","sleep","answer"};
    for (int i=0;i<15;++i) if (word==names[i]) {
        tp(135801,2420,628702,253,.864);
        part=i; trial=120; return true;
    }
    return false;
}
struct Line { const char* who; const char* english; const wchar_t* korean; };
extern const Line lines[];
Input controls(bool& leave);
int slate(const Run& r,bool active,bool korean,bool waiting);
int logbook(int best,int last,int drills,bool korean);
}
