#pragma once
#include "tide_bay.h" // JOY tide
#include "seaplane_sim.h"
#include "rig.h"

namespace trmod::citymix { struct Scene; class Bank; }
namespace trmod::seaplane {
inline bool offered() { return rig::is(rig::Ninth) || rig::visiting(rig::Ninth); }
// Copy under a short lock. No GL work or simulation under that lock.
inline std::mutex frameLock;
inline Run frame;
inline bool visible=false;
inline bool borrowed=false,aboardPlane=false; // control thread, loan and rider belong to the run
inline bool snapshot(Run& copy) {
    std::lock_guard<std::mutex> guard(frameLock);
    if(visible) copy=frame;
    return visible;
}
inline float bob(const Run& r) { return tide::share((pier+launchZ)/block,(gap-launchSide)/block)*tide::now()+.046f*sinf(r.ticks*.065f); }
inline float loading(const Run& r) {
    float u=fminf(1,fmaxf(0,(r.loading*4-r.boxes-.12f)/.88f));
    return u*u*(3-2*u);
}
void draw(float frameData[][4]);
void close_gl();
void mix(citymix::Scene&,const citymix::Bank&,const float* ear,const float* look);
}
