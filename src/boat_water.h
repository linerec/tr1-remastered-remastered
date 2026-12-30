#pragma once
#include "boat_sim.h"
#include "lock.h"
#include <cstdint>
namespace trmod::boat {
constexpr float unit=434, ox=180*block, oz=488*block;
void shore(const uint32_t* map);
void weather(double seconds,float rough,float hour=12);
bool oceanBounds(float uv[4]);
void mask(const uint8_t* pixels,int width,int height,float x,float z);
struct Harbour:Lake {
    lock::Leaf gate[lock::kLeaves]={};
    int gates=0;
    float time=0,storm=0,hour=12;
    bool flat=false;
    void update();
    Water at(float x,float z) override;
    bool wall(float x,float z,float radius,float& dx,float& dz) override;
};
}
