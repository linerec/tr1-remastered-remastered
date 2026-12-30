#pragma once
#include "flat_grid.h"
#include <vector>
namespace trmod::city { struct File; }
namespace trmod::flats {
struct Grain { unsigned char depth,bar,rock,shell; };
struct Bed {
    sand::Shore shore;
    const Grain* grains=nullptr;
    const short* join=nullptr;
    bool read(const city::File&);
    const Grain& at(float x,float z) const;
    float pool(float x,float z) const;
};
struct Corner { float p[4],n[4],soil[4]; };
void form(const Bed&,std::vector<Corner>&,std::vector<unsigned>&);
void exposure(float* age,int day,float hour);
struct Mark { float x,z,angle,time; };
void wheels(const float* p,float dx,float dz,float width);
void step(float x,float z,float angle,float time);
const Mark* marks(float time);
constexpr int across=256,along=256;
extern const char *vertex,*lighting,*fragment;
}
