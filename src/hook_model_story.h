// Shared by the quest runner and its offline walk-through. The gear, visit and proof
// of each catch live outside the slots.
#pragma once
#include "hook_model.h"
#include "hook_kept.h"
#include <atomic>

namespace trmod { namespace hook_model {
struct Target {
    const char* flag;
    float x,z,radius,below; // x,z in blocks, highest acceptable numeric y
};
// From the two ends of each fascia and the crane pivots in THNG.
// Runtime world coordinates (city_game.cpp): x=u-180, z=v+488.
constexpr Target targets[]={
    {"line_maps",18.11f,755.72f,2.6f,-300},{"line_milk",15.70f,763.60f,2.0f,-300},
    {"line_green",287.33f,758.93f,4,200},{"line_blue",287.33f,741.97f,4,200},
    {"line_keys",17.58f,759.46f,2.25f,-150},{"line_pub",27.01f,755.44f,2.4f,-150},
    {"line_gallery",14.13f,766.61f,2.5f,-600},{"line_star",26.72f,757.16f,2.4f,-600},
    {"line_clock",16.52f,762.11f,2.1f,-300},{"line_rail",-9,722,4.5f,2100},
    {"line_slate_roof",119,82.5f,4.7f,-5750},{"line_clock_roof",75.58f,46.95f,4.7f,890}
};
struct Prize {const char* flag;hook_kept::Bit bit;};
constexpr Prize prizes[]={
    {"line_owned",hook_kept::Thrower},{"line_rope",hook_kept::Rope},{"line_winch",hook_kept::Winch},
    {"line_felt",hook_kept::Felt},{"line_chalk",hook_kept::Chalk},{"line_tied",hook_kept::Tied},
    {"line_fired",hook_kept::Fired},{"line_rang",hook_kept::Rang},{"line_thanks",hook_kept::Thanks}
};
inline std::atomic<bool>& chiming(){static std::atomic<bool> pending{false};return pending;}
inline std::atomic<bool>& atHome(){static std::atomic<bool> home{false};return home;}
// One guest slot. A shopkeeper steps out at the nearest door. The other
// voices stay behind the glass. High Street keeps its own Kit and Joyce.
inline const char* nearest(float x,float z){
    if(std::abs(x-289.f)<12 && std::abs(z-759.f)<12)return "line_near_winch";
    if(x<12 || x>23 || z<751 || z>772)return "";
    if(z>763)return "line_near_chalk";
    return z<758.95f?"line_near_rope":"line_near_felt";
}
inline std::atomic<bool>& sheaveSet(){static std::atomic<bool> set{false};return set;}
inline bool flag(const std::string& name){
    if(name=="line_ready")return hook_kept::allowed(true);
    if(name=="line_sheave")return sheaveSet();
    for(auto& p:prizes)if(name==p.flag)return hook_kept::has(p.bit);
    unsigned bit=2048;
    for(auto& t:targets){
        if(name==t.flag)return (hook_kept::detail::store().bits.load()&bit)!=0;
        bit*=2;
    }
    return false;
}
inline bool award(const std::string& name){
    if(name.compare(0,5,"line_"))return false;
    for(auto& p:prizes)if(name==p.flag){hook_kept::give(p.bit);return true;}
    return false;
}
inline void caught(V3 p){
    if(!atHome() || !hook_kept::allowed(true))return;
    unsigned bits=hook_kept::Fired;
    if(kit::length(p-sheave)<390)sheaveSet()=true;
    if(kit::length(p-bell)<280 || (std::abs(p.x-112.5f*1024)<725 && std::abs(p.z-82.5f*1024)<840 &&
        p.y<-9300 && p.y>-11450)){
        bits|=hook_kept::Rang;
        chiming()=true;
    }
    // Several high street fascias share a building. Credit only the
    // closest one, and test height against that one even if it fails.
    unsigned bit=2048,nearestBit=0;
    float distance=1.e10f;
    for(auto& t:targets){
        float dx=p.x/1024-t.x,dz=p.z/1024-t.z;
        float d=dx*dx+dz*dz;
        if(d<distance && d<t.radius*t.radius){
            distance=d;
            nearestBit=p.y<t.below?bit:0;
        }
        bit*=2;
    }
    hook_kept::detail::change(bits|nearestBit,0);
}
} }
