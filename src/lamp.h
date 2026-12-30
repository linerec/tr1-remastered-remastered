#pragma once
#include <atomic>
#include <cstdint>
#include <mutex>
namespace trmod {
struct Mod;
extern Mod lamp_mod, quiet_mod;
bool quiet_underground();
namespace lamp {
void left_for_her();                         // the last train has gone
bool raised();                                // the story also lends it at the counter
void lend(bool on);
bool covers(float x,float y,float z);          // level coordinates

struct Light {
    float at[4]={}, glow[4]={};               // xyz, radius; strength, warmth
};
static_assert(sizeof(Light)==8*sizeof(float),"two vec4s in the city and level programs");
using Edge=void (*)(float,float,float,float,float,float);
struct Link {
    std::atomic<int> oil{3600}; // beside the stage's signal count
    std::atomic<bool> have{false},selected{false},equip{false},take{false},stow{false};
    void (*test)(const char*)=nullptr;
    void (*audio)(short*,int)=nullptr;
    void (*pose)(uint8_t*)=nullptr;
    int (*flinch)(uint8_t*,int,bool)=nullptr;
    void (*doors)(Edge)=nullptr;
    void (*grips)(Edge)=nullptr;               // optional moving room grips, city coordinates
    std::mutex lock;
    Light town,level;
};
inline Link& link(){static Link l;return l;}
inline Light light(bool city){
    auto& l=link();
    std::lock_guard<std::mutex> guard(l.lock);
    return city?l.town:l.level;
}
} }
