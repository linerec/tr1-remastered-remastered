#pragma once
#include "../src/home_anim.h"
#include "../src/home_tail.h"
#include "../src/home_road.h"
#include <cassert>

inline void homeAnimTests() {
    using namespace trmod::homebuild;
    auto rejects=[](auto run) {
        try { run(); } catch (const std::runtime_error&) { return true; }
        return false;
    };
    // Converting TR1 joint rotations to a world pose and back must keep
    // the exact packed words, including upside-down and negative angles.
    for (unsigned angles:{0u,0x10000u,0x3ff80bfeu,0x002ffc00u,0x0ff0040fu})
        assert(home_anim::quantize(home_anim::rot(angles))==angles);
    assert(home_anim::ease(0,1,3)==0 && home_anim::ease(2,1,3)==.5 && home_anim::ease(9,1,3)==1);
    home_anim::Data out;
    assert(rejects([&] { home_anim::rider(out,{},{},{},21200); }));
    assert(rejects([&] { home_tail::nav(out,{},{},{},27116); }));
    assert(out.empty());

    // Clip a triangle at its midpoint. UVs interpolate with ties to even,
    // lighting comes from the first corner and the normal is recalculated.
    road::Tri t{};
    road::set(t[1],0,200);
    road::set(t[2],2,100);
    t[1][15]=255;
    t[0][12]=91;
    const road::Bytes cut{100,0,1,1,0};
    road::Plan plan{cut,0};
    auto q=road::clip(t,plan);
    assert(road::get(q[1],0)==100 && road::get(q[2],2)==50);
    assert(q[1][15]==128 && q[2][12]==91 && q[0][9]==254);
    assert(rejects([&] { road::clip(t,plan); }));
    assert(rejects([&] { road::set(t[1],2,32768); }));
    assert(rejects([] { road::build({},{},{}); }));
}
