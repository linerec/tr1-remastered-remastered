// The two drawings share a solid. Walking and riding see the same shaft, stepping sees the kerb.
#include "../src/home_yard.h"
#include <cassert>
#include <fstream>
#include <iterator>

using namespace trmod;
int main(int argc, char** argv) {
    yard::Yard y;
    country::Field land;
    if (argc==2) {
        std::ifstream in(argv[1], std::ios::binary);
        const std::vector<unsigned char> b((std::istreambuf_iterator<char>(in)), {});
        assert(b.size()>60);
        uint32_t phd;
        memcpy(&phd,b.data()+24,4);
        assert(!country::parse(b.data(),b.size(),phd,land));
        y.load(land);
        assert(y.stones.size()==78 && y.sides.size()==48);
        double dx=0, dz=0;
        for (int x=127*1024; x<133*1024; x+=16)
            for (int z=83*1024+128; z<85*1024-128; z+=16) {
                assert(y.floor(x,z,0)==0);
                assert(!y.sides.push(86,-1792,x,z,112,dx,dz));
                assert(!y.sides.push(86,-1792,x,z,45,dx,dz));
            }
        printf("24 plots, 48 upright contacts, 4.13 m clear\n");
    }
    const int x=129*1024+330, z=87*1024+512;
    const yard::Stone stones[]={{x-70,x+70,-2768,-2008,z-300,z+300},
                                {x+90,x+640,-2128,-2008,z-280,z+280}};
    country::Field::Part part={"YARD",{}};
    part.data.resize(sizeof stones);
    memcpy(part.data.data(),stones,sizeof stones);
    land.more={part};
    y.load(land);
    assert(y.sides.size()==1);
    assert(y.floor(x+69,z,-2048)==-2768 && y.floor(x+71,z,-2048)==-2048);
    assert(y.floor(x+350,z,-2048)==-2128);
    double dx=0, dz=0;
    assert(y.sides.push(86,-2048,x-114,z,45,dx,dz) && dx<0);
    assert(!y.sides.push(86,-2048,x-116,z,45,dx,dz));
    assert(!y.sides.push(86,-2768,x,z,45,dx,dz));
    furniture::Track t{};
    t.room=86; t.last={x-250,z}; t.y=-2048;
    assert(y.sides.move(t,86,t.y,{x+250,z}).x<=x-182);
    land.more.clear();
    y.load(land);
    assert(!y.sides.active && y.stones.empty());
    // JOY home: she can move along either side and step off the rail.
    land.rooms[120/8]=1;
    contacts::Strip rail={0,0,1024,0,-640,50,40,120};
    country::Field::Part span={"RAIL",{}};
    span.data.resize(sizeof rail);
    memcpy(span.data.data(),&rail,sizeof rail);
    land.more={span};
    y.load(land);
    assert(y.rails.size()==1);
    for (int sign : {-1,1}) {
        t.room=120; t.y=0; t.last={256,sign*200};
        auto p=y.rails.move(t,120,0,{512,-sign*200});
        assert(sign*p.z>=152 && p.x==512);
        assert(!y.rails.push(120,-640,512,0,112,dx,dz));
    }
    land.more[0].data.pop_back();
    y.load(land);
    assert(!y.rails.active);
}
