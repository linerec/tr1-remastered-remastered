// JOY lure. Only draw and rack run on the render thread.
#pragma once
#include "toys.h"

namespace trmod {
namespace fight { struct Fleck; }
namespace city { struct Person; struct PersonState; }
namespace lures {
void open(toys::Sections get,const toys::Table& table);
void clock(double seconds,double freightTime=-1); // JOY mend2
void step(toys::P feet,float hour,float wind);
void glance(unsigned id,float x,float y,float z,float yaw,city::PersonState& state);
void join(std::vector<city::Person>& out);
void draw(std::vector<city::Moving>& out);
int steam(fight::Fleck* out,int room);
void rack(std::vector<city::Moving>& out,int model,const float* p,float yaw,float pitch,float lean);
} }
