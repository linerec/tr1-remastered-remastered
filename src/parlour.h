// Bassi's. Control thread except for the copy read by the picture.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <string>
#include "parlour_stage.h"
#include "parlour_record.h"

namespace trmod { namespace parlour {
inline bool winter(int day) { return day < 59 || day >= 334; }
inline float ease(float x) { x=std::clamp(x,0.f,1.f); return x*x*(3-2*x); }
struct Serving {
    bool hot=false;
    int left=0, lift=0, age=0;
    bool order(int day) {
        if (left || lift) return false;
        hot=winter(day); left=3; age=0; return true;
    }
    void taste() { if (left && !lift) lift=1; }
    float up() const { return ease(lift/12.f)*ease((35-lift)/13.f); }
    bool step(bool walking) {
        if (!lift && left && walking && ++age>=125) taste();
        if (!lift) return false;
        if (++lift==15) { --left; return true; }
        if (lift>=35) lift=age=0;
        return false;
    }
};
struct Point {
    float x=0,y=0,z=0;
    Point operator+(Point b) const { return {x+b.x,y+b.y,z+b.z}; }
    Point operator-(Point b) const { return {x-b.x,y-b.y,z-b.z}; }
    Point operator*(float k) const { return {x*k,y*k,z*k}; }
};
struct Picture {
    Point origin{}, food{};
    float c=0,s=0, lamps=0;
    Serving serving;
    Stage tray;
    Disc disc;
    bool set=false;
    bool visible=false;
};
inline std::mutex gate;
inline Picture picture;
inline Picture read() { const std::lock_guard<std::mutex> hold(gate); return picture; }
inline void publish(const Picture& q) { const std::lock_guard<std::mutex> hold(gate); picture=q; }
inline Serving serving;
inline bool chair=false, sitting=false;
inline int sitTest=0, trial=0, command=0;
inline Stage stage;
inline std::atomic<bool> playing{false};
struct Pad { unsigned bits=0; short x=0,y=0; };
inline Pad pad;
inline unsigned poll(unsigned f, void* raw) {
    if (!playing.load(std::memory_order_relaxed)) return f;
    auto* a=static_cast<short*>(raw);
    pad.bits=f;
    if (a) { pad.x=a[0]; pad.y=a[1]; a[0]=a[1]=0; }
    return f & ~0x02001c7fu;
}
template<class Stream,class Teleport> bool test(Stream& in,Teleport tp) {
    std::string word;
    in >> word;
    if (word=="tray" || word=="act" || word=="done") {
        int n=word=="done"?4:0;
        if (word=="act" && (!(in>>n) || n<1 || n>3)) return false;
        tp(136609,2312,588777,253,-179.43);
        trial=90; command=n;
        return true;
    }
    if (word=="record") {
        tp(136609,2312,588777,253,-179.43);
        if (!record.disc.spinning()) { record.test=true; play(); }
        return true;
    }
    if (word=="sit") { tp(135186,2312,588299,253,-179.43); sitTest=60; return true; }
    return false;
}
} }
