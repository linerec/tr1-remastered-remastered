// JOY night. The control thread stages one frame, the renderer takes a copy.
#pragma once
#include "toys.h"
namespace trmod {
namespace city { struct GuestLamp; struct Person; }
namespace traffic { struct Obstacle; }
namespace fight { struct Fleck; }
namespace nights {
void open(toys::Sections get,const toys::Table& table);
void step(toys::P feet,float yaw,bool walking,float hour,int day,std::vector<traffic::Obstacle>& seen);
void contact(const toys::Tick& t);
void join(std::vector<city::Person>& out);
void draw(std::vector<city::Moving>& out);
void lights(std::vector<city::GuestLamp>& out);
int steam(fight::Fleck* out,int room);
const wchar_t* caption(bool ko);
void nearby(float x0,float z0,float x1,float z1,float low,float high,void* ctx,toys::Visit fn);
void delivery(int row,toys::P& at,bool& open);
} }
