#pragma once
#include "rescue_sim.h"
#include <atomic>
#include <mutex>
namespace trmod { namespace rescue {
constexpr float x0=344.05f*1024, z0=120.72f*1024;
inline Point town(Point a) { return {x0+a.x*434,a.y*434,z0+a.z*434}; }
inline Point local(float x,float y,float z) {
    return {(x+180*1024-x0)/434,(2560-y)/434,(z-488*1024-z0)/434};
}
struct Scene {
    Sim sim;
    bool on=false;
    float crowd=0;
    Point feet{};
};
inline std::atomic<int> board{-1}; // -1 before the rescue, otherwise best decimetres
inline std::atomic<float> gale{0};
template<class Air,class Sky> void weather(Air& a,Sky& sky) {
    float k=gale.load();
    if (k<=0) return;
    a.on=true;
    if (a.wind<.808f*k) a.wind=.808f*k; // force eight on the town's scale
    if (a.rain<.86f*k) a.rain=.86f*k;
    if (a.cloud<k) a.cloud=k;
    if (a.fog<.19f*k) a.fog=.19f*k;
    sky.from_x=sky.from_x*(1-k);
    sky.from_z=sky.from_z*(1-k)-k;
}
inline std::atomic<bool> active{false}, loan{false};
inline Scene shown;
inline std::mutex guard;
inline Scene read() { const std::lock_guard<std::mutex> hold(guard); return shown; }
inline float lift(const Sim& s) { return s.stage==Ashore?1.f:s.stage==Alongside?ease((s.age-.4f)/4.25f):0.f; }
inline Point casualty(const Sim& s) {
    Point from=s.boat().on(-2.85f,1.05f,.51f);
    const float f=lift(s);
    Point p=mix(from,{1.12f,.18f,1.9f},ease((f-.45f)/.55f));
    // Clear the coping vertically before the derrick swings inboard.
    p.y=from.y+(1.03f-from.y)*ease(f/.54f)-.85f*ease((f-.8f)/.2f);
    return p;
}
constexpr Point ladderTop{1.54f,.08f,3.48f};
inline Point ladderBottom(const Sim& s) { return s.boat().on(-4.04f,1.04f,-.68f); }
inline Point lantern(int i) { return i?Point{-2.1f,1.1f,-2.4f}:Point{.01f,1.1f,3.6f}; }
constexpr Point cameraAt{-3.25f,1.56f,2.63f};
inline Point helper(int i,Point feet) {
    return {feet.x-1.02f-1.04f*(i/2),0,feet.z+((i&1)?.43f:-.43f)};
}
// Control thread, whether or not the gear is in hand.
void world(bool home,Point feet,bool play,bool pull,bool leave);
bool aim(Point origin,Point direction,bool fire,bool& hit);
bool working();
void pose();
void test(const char* word);
} }
