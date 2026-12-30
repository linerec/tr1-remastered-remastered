// Railway fog signals. Fixed 30 Hz clock, room metres, y up.
#pragma once
#include "beasts_pose.h"
#include <mutex>

namespace trmod::city::charge {
using beasts::V;
constexpr int fuse=33, burn=420, most=12;
constexpr float radius=4.5f;
struct Contact { float t=1; V normal; };
struct Tin {
    V p, v;
    int age=-1, strikes=0, room=-1;
    bool still=false;
    bool red() const { return age>=fuse; }
    void cast(V palm,V target) {
        // The first skip takes the last half metre on a level floor.
        p=palm;
        v=(target-palm)*(1.f/.94f);
        v.y=(target.y-palm.y)/.86f+4.2183f;
        age=strikes=0;
        still=false;
    }
    template<class Trace> bool step(Trace trace) {
        if (age<0) return false;
        if (++age>=fuse+burn) { age=-1; return false; }
        if (!still) {
            constexpr float dt=1.f/30;
            const V gravity{0,-9.81f,0};
            const V q=p+(v+gravity*(.5f*dt))*dt;
            Contact hit=trace(p,q);
            if (hit.t>=1) { p=q; v=v+gravity*dt; }
            else {
                V n=hit.normal;
                if (dot(n,v)>0) n=n*(-1);
                p=mix(p,q,hit.t)+n*.016f;
                v=v+gravity*(hit.t*dt);
                ++strikes;
                if (n.y>.6f && (strikes>=2 || v.y>-.85f || red())) { v={}; still=true; }
                else {
                    const float impact=dot(n,v);
                    v=(v-n*impact)*.36f-n*(impact*(strikes<2?.19f:0.f));
                }
            }
        }
        return age==fuse;
    }
};
struct Rack {
    Tin tins[most];
    // The pack ticks outside the room lock. Drain these on the next room tick.
    struct Cue { const char* name; V p; } pending[8]{};
    int waiting=0, here=-1;
    void cue(const char* name,V p) {
        if (waiting<8) pending[waiting++]={name,p};
    }
    Tin* freeTin() {
        for (auto& t:tins) if (t.age<0) return &t;
        return nullptr;
    }
    bool lit(V p) const {
        for (const auto& t:tins) if (t.room==here && t.red() && dot(t.p-p,t.p-p)<=radius*radius) return true;
        return false;
    }
};
inline Rack& rack() { static Rack r; return r; }

// One copy goes to the renderer. xyz in city units, w seconds since ignition.
struct Lights { float at[most][4]{}; int count=0, pad[3]{}; };
struct Picture { std::mutex lock; Lights lights; };
inline Picture& picture() { static Picture p; return p; }
inline void publish(const Lights& l) {
    auto& p=picture();
    const std::lock_guard<std::mutex> hold(p.lock);
    p.lights=l;
}
inline Lights lights() {
    auto& p=picture();
    const std::lock_guard<std::mutex> hold(p.lock);
    return p.lights;
}
}
