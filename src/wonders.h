// JOY wonder. Everything except draw belongs to the control thread.
#pragma once
#include "toys.h"

namespace trmod {
namespace city { struct Person; }
namespace traffic { struct Obstacle; class Traffic; }
namespace wonders {
void open(toys::Sections get,const toys::Table& table);
void contact(const toys::Tick& t);
void step(toys::P feet,float yaw,bool walking,float hour,int day,float wet,std::vector<traffic::Obstacle>& seen,const traffic::Traffic* cars=nullptr);
void join(std::vector<city::Person>& people);
void draw(std::vector<city::Moving>& out);
void nearby(float x0,float z0,float x1,float z1,float low,float high,void* ctx,toys::Visit fn);
int board(float& x,float& y,float& z,int side);
} }
