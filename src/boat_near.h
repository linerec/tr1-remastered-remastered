#pragma once
#include "boat_sim.h"
#include <mutex>
#include <cmath>

namespace trmod::boat {
struct Nearby {
    Hull hull;
    Wash wash;
    bool active=false;
    std::mutex gate;
    void publish(const Hull& s,bool moving) {
        std::lock_guard<std::mutex> hold(gate);
        active=moving; hull=s; wash.add(s);
    }
    float wave(float x,float z) {
        std::lock_guard<std::mutex> hold(gate);
        if(std::abs(x/434-hull.x)>240 || std::abs(z/434-hull.z)>240) return 0;
        return wash.at(x/434,z/434);
    }
    void avoid(float& x,float& z,float radius,float* bird=nullptr) {
        std::lock_guard<std::mutex> hold(gate);
        if(!active || std::abs(x/434-hull.x)>50 || std::abs(z/434-hull.z)>50) return;
        float dx,dz;
        float gap=clearance(hull,x/434,z/434,radius,dx,dz);
        if(bird) *bird+=gap*434;
        else { x+=dx*434; z+=dz*434; }
    }
};
inline Nearby nearBoat;
}
