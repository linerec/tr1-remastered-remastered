#pragma once
#include <atomic>

namespace trmod {
namespace city { namespace wild { struct Motion; } }
struct Mod;
extern Mod hook_mod;
namespace hook {
// Connection points also used by modules that are built on their own.
struct Link {
    void (*bite)(int,int,float,float,float)=nullptr; // town only, level units
    bool (*control)()=nullptr;
    void (*test)(const char*)=nullptr;
    void (*camera)(int&,int&,int&,int&,int&,int&)=nullptr;
    int (*pace)(int)=nullptr;
    void (*audio)(short*,int)=nullptr;
    std::atomic<int> metres{0};
    std::atomic<bool> equip{false}, selected{false};
    std::atomic<float> lens{1};
};
inline Link& link() { static Link l; return l; }
bool busy();                                  // control thread: owns her feet
void through(const city::wild::Motion& m, bool reset);
enum Fitting { Bell=1, Shutter, Lever, Hat, Rail, Bollard, Street };
void fitting(int kind,int id,float x,float y,float z); // offer each tick, level units
bool pulled(int kind,int id);                 // true once per tug
} }
