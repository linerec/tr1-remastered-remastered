#pragma once
#include "bike_sim.h"

namespace trmod { namespace cycle {
constexpr float axle = 223.f;
constexpr int compress = 18;
inline bike::Tuning tuning() {
    bike::Tuning t;
    t.top=86; t.reverse=9; t.accel=2.1f; t.brake=4.8f; t.coast=.68f;
    t.circle=620; t.side=6.5f; t.lean_max=.46f; t.climb=160; t.drop=1350;
    return t;
}
struct Hop {
    int charge=0, landing=0;
    bool held=false;
    float tuck() const {
        return charge ? float(charge)/compress : .83f*landing/6;
    }
    bool update(bike::State& s, bool down, bool enabled) {
        if (landing) --landing;
        if (!enabled || !(s.gf && s.gr)) {
            held=down;
            charge=0;
            return false;
        }
        if (down && (!held || charge)) {
            if (charge<compress) ++charge;
        } else if (!down && held && charge) {
            float impulse = 34 + 34*tuck();
            s.vf=-impulse-2; s.vr=-impulse+2;
            s.gf=s.gr=false;
            held=false;
            charge=0;
            return true;
        }
        held=down;
        return false;
    }
};
} }
