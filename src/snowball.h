#pragma once
#include <cstdint>
namespace trmod {
namespace city { struct Person; bool loose_cap(unsigned look); namespace playground { bool snow(float,float,float); } }
namespace snowball {
void step(uint8_t*,bool);
void walker(unsigned citizen,city::Person&);
const wchar_t* caption(bool ko);
struct Dot { float x,y,z; int kind,age; };
struct Picture { Dot dot[48]; int count=0; };
Picture view();
} }
