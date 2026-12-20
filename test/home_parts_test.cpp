// Synthetic Home inputs, no game installation or graphics context required.
#include "../src/home_grips.h"
#include "../src/home_doors.h"
#include "../src/home_dressing.h"
#include "../src/home_lighting.h"
#include <cassert>
#include <iostream>

using namespace trmod::homebuild;
using rooms::Bytes;

template<class F> static void rejected(F fn) {
    try { fn(); }
    catch (const std::runtime_error&) { return; }
    assert(false);
}

static void testGeometry() {
    // One TR2 room vertex. Reverse X and Z, drop the second light and shift Y.
    const Bytes wall{1,0, 2,0, 3,0, 50,0, 48,0, 56,0};
    Bytes plan{'R','M','S','1',8,0,0,0, 2,2, 7,0,0,0,0,1,0,
               10,0,0,0, 255,255,255,255, 30,0,0,0, 0};
    const Bytes expected{9,0, 1,0, 27,0, 50,0};
    assert(rooms::make({}, {}, wall, plan) == expected);
    rejected([&]{ rooms::make({}, {}, {}, plan); });
    rejected([&]{ lighting::make({}, {}, wall, plan); });
    plan[4] = 7;
    rejected([&]{ rooms::make({}, {}, wall, plan); });
    plan[4] = 8;
    plan.push_back(0);
    rejected([&]{ rooms::make({}, {}, wall, plan); });
    plan.resize(plan.size()-2);
    rejected([&]{ rooms::make({}, {}, wall, plan); });

    // Two independent signed slope bytes, followed by a floor command.
    const Bytes floor{2,254,3,16};
    plan = {'R','M','S','1',4,0,0,0,
            4,0,0,0,0,1,1,0,0,0,0,
            4,1,0,0,0,1,1,0,0,0,0,
            6,2,0,0,0,1,1,0};
    assert(rooms::make(floor, {}, {}, plan) == Bytes({254,2,3,128}));
    plan[9] = 255;
    rejected([&]{ rooms::make(floor, {}, {}, plan); });
}

static void testLighting() {
    Bytes wall(48);
    for (int face = 0; face < 12; ++face)
        wall[face*4] = static_cast<unsigned char>(face);
    Bytes plan{'L','I','T','1',48,0,0,0, 2,2, 4,0,0,0,0,2,0,0,0, 0};
    auto rotated = lighting::make({}, {}, wall, plan);
    const int expected[]{7,6,8,9,11,10, 1,0,2,3,5,4};
    for (int j = 0; j < 12; ++j) assert(rotated[4*j] == expected[j]);
    wall.pop_back();
    rejected([&]{ lighting::make({}, {}, wall, plan); });

    // Probe averaging skips empty sectors. Tunnel exposure keeps alpha
    // and rounds half-integers to the nearest even component.
    Bytes probes(72);
    probes[0] = 1;
    probes[1] = 3;
    probes[3] = 255;
    probes[48] = 5;
    probes[49] = 7;
    probes[51] = 255;
    plan = {'L','I','T','1',48,0,0,0,
            6,0,0,0,0,3,0,0,0,1,0,0,0,
            7,0,0,0,0,1,0,0,0,0,0,0,0,0,0,224,63,0};
    auto probesOut = lighting::make(probes, {}, {}, plan);
    assert(probesOut[0] == 3 && probesOut[1] == 5 && probesOut[3] == 255);
    assert(probesOut[24] == 0 && probesOut[25] == 2 && probesOut[27] == 255);
    probes[3] = probes[51] = 0;
    rejected([&]{ lighting::make(probes, {}, {}, plan); });
}

static void testHands() {
    using namespace grips::detail;
    // A known rigid rotation fitted to a nonsingular covariance matrix.
    const M quarterTurn{{{0.,-1.,0.}, {1.,0.,0.}, {0.,0.,1.}}};
    auto fitted = rotation(quarterTurn);
    for (int j = 0; j < 3; ++j) {
        V diff = fitted[j]-quarterTurn[j];
        assert(dot(diff,diff) < 1.e-20);
    }
    rejected([]{ grips::make({},{}); });
    rejected([]{ grips::make(Bytes(61920),Bytes(61920)); });
}

static void testDoorCuts() {
    Bytes wall(40);
    wall[0]=10;
    wall[11]=3;
    wall[12]=9;
    wall[20]=14;
    wall[31]=4;
    wall[32]=11;
    // The cut interpolates lighting, keeps the first endpoint's texture and
    // uses the integer intersection with the plane.
    Bytes plan{'D','O','R','1',2,0,0,0,0,2,20,0,0,0,
               4,0,0,0,0,1,0,0,0,0,0,0,0,0,0,224,63,12,0,0,0,0,0};
    auto result=doors::build(plan,{},wall);
    assert(result.size()==60 && result[40]==12 && result[51]==3 && result[52]==10);
    plan.pop_back();
    rejected([&]{ doors::build(plan,{},wall); });
}

static void testStreet() {
    dressing::Ground g{};
    g.shadows.push_back({0.,0.,16.,16.,.5});
    dressing::Point a{},b{},c{};
    a[0]=-1;
    b[0]=8;
    c[2]=8;
    for (auto p : {&a,&b,&c}) {
        (*p)[1]=2560;
        (*p)[7]=300;
        (*p)[8]=100;
    }
    assert(dressing::midpoint(a,c)[0]==-1);
    dressing::Triangle tri{a,b,c};
    assert(g.select(tri,{300,301,302,303}));
    g.emit(tri,2);
    assert(g.points.size()==48 && g.points.front()[8]==50);
    dressing::Result out;
    g.weld(out,0);
    assert(out.indices.size()==4*48 && out.vertices.size()==20*15);
    auto id=scene::read<unsigned>(out.indices,0);
    assert(dressing::unpack(out.vertices,id)==g.points.front());
    rejected([]{ dressing::build({}, {}, {}); });
}

int main() {
    testDoorCuts();
    testStreet();
    testGeometry();
    testLighting();
    testHands();
    std::cout << "RESULT: ALL PASS\n";
}
